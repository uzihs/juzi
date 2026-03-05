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
        auto currentSample = static_cast<float> (std::sin (currentAngle)) * level * envelope;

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

} // namespace juzi
