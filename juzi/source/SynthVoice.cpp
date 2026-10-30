#include "../include/SynthVoice.h"
#include "../include/juzi_consts.h"
#include <algorithm>
#include <cstddef>
#include <cmath>

namespace juzi
{

namespace
{
double pitchWheelToFrequencyRatio (int pitchWheelPosition)
{
    constexpr auto centre = 8192.0;
    const auto bend = juce::jlimit (-1.0, 1.0, (static_cast<double> (pitchWheelPosition) - centre) / (centre - 1.0));
    return std::exp2 (bend * pitchBendRangeSemitones / 12.0);
}
} // namespace

bool SynthVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return sound != nullptr;
}

void SynthVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound* /*sound*/,
                            int currentPitchWheelPosition)
{
    level = velocity;
    lastOutputMagnitude = 0.0f;
    renderedSinceStart = false;

    noteFrequencyHz = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
    pitchBendRatio = pitchWheelToFrequencyRatio (currentPitchWheelPosition);

    for (size_t o = 0; o < numOscs; ++o)
    {
        oscillators[o].reset ();
        oscillators[o].setSampleRate (getSampleRate ());
        oscillators[o].setShape (oscShapes[o]);
    }
    updateOscillatorFrequencies ();
    modWheel.setCurrentAndTargetValue (modWheel.getTargetValue ());

    for (auto& adsr : adsrs)
    {
        const auto adsrIndex = static_cast<size_t> (&adsr - adsrs.data ());
        adsr.setSampleRate (getSampleRate ());
        auto params = adsrParams[adsrIndex];
        if (polyphonicAttackFloor && modAmounts[adsrIndex][static_cast<size_t> (ModDest::Vca)].getTargetValue () > 0.0f)
            params.attack = std::max (params.attack, 2.0f * polyphonyHeadroomRampSeconds);
        adsr.setParameters (params);
        adsr.noteOn ();
    }

    for (auto& lfo : lfos)
    {
        lfo.reset ();
        lfo.setSampleRate (getSampleRate ());
    }

    filter.reset ();
}

void SynthVoice::stopNote (float /*velocity*/, bool allowTailOff)
{
    if (allowTailOff)
    {
        for (auto& adsr : adsrs)
            adsr.noteOff ();
    }
    else
    {
        for (auto& adsr : adsrs)
            adsr.reset ();
        clearCurrentNote ();
    }
}

void SynthVoice::pitchWheelMoved (int newPitchWheelValue)
{
    pitchBendRatio = pitchWheelToFrequencyRatio (newPitchWheelValue);
    updateOscillatorFrequencies ();
}

void SynthVoice::controllerMoved (int controllerNumber, int newControllerValue)
{
    if (controllerNumber == modWheelController)
        setModWheel (newControllerValue);
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples)
{
    if (!isVoiceActive ())
        return;

    for (int sample = 0; sample < numSamples; ++sample)
    {
        bool activeBeforeSample = false;
        for (const auto& adsr : adsrs)
            activeBeforeSample = activeBeforeSample || adsr.isActive ();

        if (!activeBeforeSample)
        {
            clearCurrentNote ();
            break;
        }

        // VCA starts at full gain; mod sources can only reduce it (multiplicative).
        // ADSR→VCA: lerps from 1.0 (no effect) to signal (full effect) based on amount.
        // LFO→VCA:  same wet/dry approach.
        float vcaGain = 1.0f;
        float filterMod = 0.0f;

        for (size_t s = 0; s < modSources.size (); ++s)
        {
            const auto& src = modSources[s];
            float signal = 0.0f;
            const auto vcaAmt = modAmounts[s][static_cast<size_t> (ModDest::Vca)].getNextValue ();
            const auto filterAmt = modAmounts[s][static_cast<size_t> (ModDest::Filter)].getNextValue ();

            switch (src.type)
            {
            case ModSourceType::ADSR:
                signal = adsrs[static_cast<size_t> (src.typeIndex)].getNextSample ();
                break;

            case ModSourceType::LFO:
                signal = lfos[static_cast<size_t> (src.typeIndex)].getNextSample ();
                break;

            case ModSourceType::ModWheel:
                signal = modWheel.getNextValue ();
                break;
            }

            if (std::fpclassify (vcaAmt) != FP_ZERO)
                vcaGain *= (1.0f - vcaAmt) + vcaAmt * signal;

            filterMod += signal * filterAmt;
        }

        vcaGain = juce::jlimit (0.0f, 1.0f, vcaGain);

        const auto currentNoiseLevel = noiseLevel.getNextValue ();
        const float noiseSample = currentNoiseLevel > 0.0f ? noiseRandom.nextFloat () * 2.0f - 1.0f : 0.0f;
        float rawSample = noiseSample * currentNoiseLevel;
        for (size_t o = 0; o < numOscs; ++o)
            rawSample += oscillators[o].getNextSample () * oscLevels[o].getNextValue ();

        // VCF: filter the raw oscillator signal before VCA gain
        const auto baseCutoff = baseCutoffHz.getNextValue ();
        float filteredSample = rawSample;
        if (filterPrepared && filterActive)
        {
            filterMod = juce::jlimit (-1.0f, 1.0f, filterMod);
            auto modulatedCutoff = (filterMod >= 0.0f) ? baseCutoff + filterMod * (20000.0f - baseCutoff)
                                                       : baseCutoff + filterMod * (baseCutoff - 20.0f);
            filter.setCutoffFrequency (juce::jlimit (20.0f, 20000.0f, modulatedCutoff));
            filteredSample = filter.processSample (0, rawSample);
        }

        // VCA: apply amplitude envelope after filter
        auto currentSample = filteredSample * level * vcaGain;
        lastOutputMagnitude = std::abs (currentSample);
        renderedSinceStart = true;

        for (int channel = 0; channel < outputBuffer.getNumChannels (); ++channel)
            outputBuffer.addSample (channel, startSample + sample, currentSample);

        bool activeAfterSample = false;
        for (const auto& adsr : adsrs)
            activeAfterSample = activeAfterSample || adsr.isActive ();

        if (activeVoiceCountBuffer != nullptr && vcaGain > 0.0f && (activeBeforeSample || activeAfterSample))
        {
            ++activeVoiceCountBuffer[startSample + sample - activeVoiceCountBufferStart];
            activeVoiceGainBuffer[startSample + sample - activeVoiceGainBufferStart] += vcaGain;
        }

        if (!activeAfterSample)
        {
            clearCurrentNote ();
            break;
        }
    }
}

void SynthVoice::setAdsrParameters (size_t index, const juce::ADSR::Parameters& params)
{
    adsrParams[index] = params;
}

void SynthVoice::setModAmounts (const std::array<std::array<float, numModDests>, numModSources>& amounts)
{
    const auto voiceActive = isVoiceActive ();
    for (size_t source = 0; source < numModSources; ++source)
        for (size_t destination = 0; destination < numModDests; ++destination)
        {
            auto& amount = modAmounts[source][destination];
            if (voiceActive)
                amount.setTargetValue (amounts[source][destination]);
            else
                amount.setCurrentAndTargetValue (amounts[source][destination]);
        }
}

void SynthVoice::setOscWaveShape (size_t index, WaveShape shape)
{
    oscShapes[index] = shape;
    oscillators[index].setShape (shape);
}

void SynthVoice::setMixLevels (float osc1, float osc2, float noise)
{
    const auto voiceActive = isVoiceActive ();
    const auto setLevel = [voiceActive] (auto& smoothLevel, float target)
    {
        if (voiceActive)
            smoothLevel.setTargetValue (target);
        else
            smoothLevel.setCurrentAndTargetValue (target);
    };
    setLevel (oscLevels[0], osc1);
    setLevel (oscLevels[1], osc2);
    setLevel (noiseLevel, noise);
}

void SynthVoice::setFilterType (FilterType type)
{
    filterActive = (type != FilterType::Off);

    using Type = juce::dsp::StateVariableTPTFilterType;
    switch (type)
    {
    case FilterType::Off:
        break;
    case FilterType::LowPass:
        filter.setType (Type::lowpass);
        break;
    case FilterType::HighPass:
        filter.setType (Type::highpass);
        break;
    case FilterType::BandPass:
        filter.setType (Type::bandpass);
        break;
    }
}

void SynthVoice::setCutoffFrequency (float frequencyHz)
{
    if (isVoiceActive ())
        baseCutoffHz.setTargetValue (frequencyHz);
    else
        baseCutoffHz.setCurrentAndTargetValue (frequencyHz);
}

void SynthVoice::prepareFilter (double sampleRate, int samplesPerBlock)
{
    constexpr double smoothingTimeSeconds = 0.01;
    baseCutoffHz.reset (sampleRate, smoothingTimeSeconds);
    for (auto& source : modAmounts)
        for (auto& amount : source)
            amount.reset (sampleRate, smoothingTimeSeconds);
    for (auto& levelToSmooth : oscLevels)
        levelToSmooth.reset (sampleRate, smoothingTimeSeconds);
    noiseLevel.reset (sampleRate, smoothingTimeSeconds);
    modWheel.reset (sampleRate, smoothingTimeSeconds);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = 1;
    filter.prepare (spec);
    filterPrepared = true;
}

void SynthVoice::setActiveVoiceBuffers (int* countBuffer, float* gainBuffer, int startSample)
{
    activeVoiceCountBuffer = countBuffer;
    activeVoiceGainBuffer = gainBuffer;
    activeVoiceCountBufferStart = startSample;
    activeVoiceGainBufferStart = startSample;
}

void SynthVoice::setPolyphonicAttackFloor (bool shouldApply)
{
    polyphonicAttackFloor = shouldApply;
}

Lfo& SynthVoice::getLfo (size_t index)
{
    return lfos[index];
}

void SynthVoice::setFrequency (double frequencyHz)
{
    noteFrequencyHz = frequencyHz;
    updateOscillatorFrequencies ();
}

void SynthVoice::setModWheel (int controllerValue)
{
    const auto position = static_cast<float> (juce::jlimit (0, 127, controllerValue)) / 127.0f;
    if (isVoiceActive () && renderedSinceStart)
        modWheel.setTargetValue (position);
    else
        modWheel.setCurrentAndTargetValue (position);
}

void SynthVoice::updateOscillatorFrequencies ()
{
    for (auto& osc : oscillators)
        osc.setFrequency (noteFrequencyHz * pitchBendRatio);
}

} // namespace juzi
