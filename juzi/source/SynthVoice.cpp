#include "../include/SynthVoice.h"
#include "../include/SynthSound.h"
#include "../include/juzi_consts.h"
#include <cstddef>

namespace juzi
{

bool SynthVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<SynthSound*> (sound) != nullptr;
}

void SynthVoice::startNote (int midiNoteNumber, float velocity,
                            juce::SynthesiserSound* /*sound*/,
                            int /*currentPitchWheelPosition*/)
{
    level = velocity;
    currentAngle = 0.0;

    auto frequencyHz = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
    angleDelta = frequencyHz * juce::MathConstants<double>::twoPi / getSampleRate();

    for (auto& adsr : adsrs)
    {
        adsr.setSampleRate (getSampleRate());
        adsr.noteOn();
    }

    for (auto& lfo : lfos)
        lfo.phase = 0.0;

    filter.reset();
}

void SynthVoice::stopNote (float /*velocity*/, bool allowTailOff)
{
    if (allowTailOff)
    {
        for (auto& adsr : adsrs)
            adsr.noteOff();
    }
    else
    {
        for (auto& adsr : adsrs)
            adsr.reset();
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int /*newPitchWheelValue*/) {}
void SynthVoice::controllerMoved (int /*controllerNumber*/, int /*newControllerValue*/) {}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                                   int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    for (auto e = 0; e < numAdsrs; ++e)
        adsrs[static_cast<size_t>(e)].setParameters (adsrParams[static_cast<size_t>(e)]);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        // Phase 1: compute modulation signal for each source
        std::array<float, numModSources> modSignals {};

        for (int s = 0; s < numModSources; ++s)
        {
            const auto& src = modSources[static_cast<size_t> (s)];

            switch (src.type)
            {
                case ModSourceType::Adsr:
                    modSignals[static_cast<size_t> (s)] = adsrs[static_cast<size_t> (src.localIndex)].getNextSample();
                    break;

                case ModSourceType::Lfo:
                {
                    auto& lfo = lfos[static_cast<size_t> (src.localIndex)];
                    modSignals[static_cast<size_t> (s)] = (computeWaveform (lfo.phase, lfo.shape) * 0.5f + 0.5f) * lfo.depth;
                    lfo.phase += static_cast<double> (lfo.rate) * juce::MathConstants<double>::twoPi / getSampleRate();
                    if (lfo.phase >= juce::MathConstants<double>::twoPi)
                        lfo.phase -= juce::MathConstants<double>::twoPi;
                    break;
                }
            }
        }

        // Phase 2: apply mod matrix — additive pass (envelope-type sources)
        float vcaGain = 0.0f;
        float filterMod = 0.0f;

        for (int s = 0; s < numModSources; ++s)
        {
            auto signal = modSignals[static_cast<size_t> (s)];
            const auto& src = modSources[static_cast<size_t> (s)];

            if (src.type != ModSourceType::Lfo)
                vcaGain += signal * modAmounts[static_cast<size_t> (s)][static_cast<size_t> (ModDest::Vca)];

            filterMod += signal * modAmounts[static_cast<size_t> (s)][static_cast<size_t> (ModDest::Filter)];
        }

        // Phase 3: multiplicative pass (oscillating sources → VCA = tremolo)
        for (int s = 0; s < numModSources; ++s)
        {
            const auto& src = modSources[static_cast<size_t> (s)];
            if (src.type == ModSourceType::Lfo)
            {
                auto amt = modAmounts[static_cast<size_t> (s)][static_cast<size_t> (ModDest::Vca)];
                if (amt > 0.0f)
                    vcaGain *= (1.0f - amt) + amt * modSignals[static_cast<size_t> (s)];
            }
        }

        vcaGain = juce::jlimit (0.0f, 1.0f, vcaGain);

        auto currentSample = computeSample (currentAngle) * level * vcaGain;

        if (filterPrepared && filterActive)
        {
            filterMod = juce::jlimit (0.0f, 1.0f, filterMod);
            auto modulatedCutoff = baseCutoffHz + filterMod * (20000.0f - baseCutoffHz);
            filter.setCutoffFrequency (juce::jlimit (20.0f, 20000.0f, modulatedCutoff));
            currentSample = filter.processSample (0, currentSample);
        }

        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
            outputBuffer.addSample (channel, startSample + sample, currentSample);

        currentAngle += angleDelta;
    }

    bool anyActive = false;
    for (const auto& adsr : adsrs)
        anyActive = anyActive || adsr.isActive();

    if (! anyActive)
        clearCurrentNote();
}

void SynthVoice::setAdsrParameters (size_t index, const juce::ADSR::Parameters& params)
{
    adsrParams[index] = params;
}

void SynthVoice::setModAmounts (const std::array<std::array<float, numModDests>, numModSources>& amounts)
{
    modAmounts = amounts;
}

void SynthVoice::setWaveShape (WaveShape shape)
{
    waveShape = shape;
}

void SynthVoice::setFilterType (FilterType type)
{
    filterActive = (type != FilterType::Off);

    using Type = juce::dsp::StateVariableTPTFilterType;
    switch (type)
    {
        case FilterType::Off:      break;
        case FilterType::LowPass:  filter.setType (Type::lowpass);  break;
        case FilterType::HighPass: filter.setType (Type::highpass); break;
        case FilterType::BandPass: filter.setType (Type::bandpass); break;
    }
}

void SynthVoice::setCutoffFrequency (float frequencyHz)
{
    baseCutoffHz = frequencyHz;
    filter.setCutoffFrequency (frequencyHz);
}

void SynthVoice::prepareFilter (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = 1;
    filter.prepare (spec);
    filterPrepared = true;
}

void SynthVoice::setLfoRate (size_t index, float rateHz)
{
    lfos[index].rate = rateHz;
}

void SynthVoice::setLfoDepth (size_t index, float depth)
{
    lfos[index].depth = depth;
}

void SynthVoice::setLfoShape (size_t index, WaveShape shape)
{
    lfos[index].shape = shape;
}

float SynthVoice::computeWaveform (double angle, WaveShape shape)
{
    switch (shape)
    {
        case WaveShape::Sine:
            return static_cast<float> (std::sin (angle));

        case WaveShape::Saw:
        {
            auto phase = std::fmod (angle, juce::MathConstants<double>::twoPi);
            if (phase < 0.0)
                phase += juce::MathConstants<double>::twoPi;
            return static_cast<float> (1.0 - phase / juce::MathConstants<double>::pi);
        }

        case WaveShape::Square:
            return std::sin (angle) >= 0.0 ? 1.0f : -1.0f;

        case WaveShape::Triangle:
        {
            auto phase = std::fmod (angle, juce::MathConstants<double>::twoPi);
            if (phase < 0.0)
                phase += juce::MathConstants<double>::twoPi;
            auto normalised = phase / juce::MathConstants<double>::twoPi;
            return static_cast<float> (4.0 * std::abs (normalised - 0.5) - 1.0);
        }

        default:
            return static_cast<float> (std::sin (angle));
    }
}

float SynthVoice::computeSample (double angle) const
{
    return computeWaveform (angle, waveShape);
}

} // namespace juzi
