#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace juzi
{

class SynthSound;

class SynthVoice final : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound* sound) override;

    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound* sound,
                    int currentPitchWheelPosition) override;

    void stopNote (float velocity, bool allowTailOff) override;

    void pitchWheelMoved (int newPitchWheelValue) override;
    void controllerMoved (int controllerNumber, int newControllerValue) override;

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                          int startSample, int numSamples) override;

    void setAdsrParameters (const juce::ADSR::Parameters& params);

private:
    juce::ADSR adsr;
    juce::ADSR::Parameters adsrParams { 0.1f, 0.1f, 0.8f, 0.3f };

    double currentAngle = 0.0;
    double angleDelta = 0.0;
    float level = 0.0f;
};

} // namespace juzi
