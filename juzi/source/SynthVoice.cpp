#include "../include/SynthVoice.h"
#include "../include/SynthSound.h"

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

    adsr.setSampleRate (getSampleRate());
    adsr.noteOn();
}

void SynthVoice::stopNote (float /*velocity*/, bool allowTailOff)
{
    if (allowTailOff)
    {
        adsr.noteOff();
    }
    else
    {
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

    adsr.setParameters (adsrParams);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        auto envelope = adsr.getNextSample();
        auto currentSample = computeSample (currentAngle) * level * envelope;

        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
            outputBuffer.addSample (channel, startSample + sample, currentSample);

        currentAngle += angleDelta;
    }

    if (! adsr.isActive())
        clearCurrentNote();
}

void SynthVoice::setAdsrParameters (const juce::ADSR::Parameters& params)
{
    adsrParams = params;
}

void SynthVoice::setWaveShape (WaveShape shape)
{
    waveShape = shape;
}

float SynthVoice::computeSample (double angle) const
{
    switch (waveShape)
    {
        case WaveShape::Sine:
            return static_cast<float> (std::sin (angle));

        case WaveShape::Saw:
        {
            // Normalise angle to [0, 2pi)
            auto phase = std::fmod (angle, juce::MathConstants<double>::twoPi);
            if (phase < 0.0)
                phase += juce::MathConstants<double>::twoPi;
            // Map [0, 2pi) to [1, -1]
            return static_cast<float> (1.0 - phase / juce::MathConstants<double>::pi);
        }

        case WaveShape::Square:
            return std::sin (angle) >= 0.0 ? 1.0f : -1.0f;

        case WaveShape::Triangle:
        {
            auto phase = std::fmod (angle, juce::MathConstants<double>::twoPi);
            if (phase < 0.0)
                phase += juce::MathConstants<double>::twoPi;
            // Map [0, 2pi) to triangle wave: up from 0 to pi, down from pi to 2pi
            auto normalised = phase / juce::MathConstants<double>::twoPi;
            return static_cast<float> (4.0 * std::abs (normalised - 0.5) - 1.0);
        }

        default:
            return static_cast<float> (std::sin (angle));
    }
}

} // namespace juzi
