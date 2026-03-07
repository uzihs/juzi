#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace juzi
{

class SynthSound;

enum class WaveShape
{
    Sine = 0,
    Saw,
    Square,
    Triangle
};

inline const juce::StringArray waveShapeNames { "Sine", "Saw", "Square", "Triangle" };

enum class FilterType
{
    Off = 0,
    LowPass,
    HighPass,
    BandPass
};

inline const juce::StringArray filterTypeNames { "Off", "Low Pass", "High Pass", "Band Pass" };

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
    void setWaveShape (WaveShape shape);
    void setFilterType (FilterType type);
    void setCutoffFrequency (float frequencyHz);
    void prepareFilter (double sampleRate, int samplesPerBlock);

private:
    juce::ADSR adsr;
    juce::ADSR::Parameters adsrParams { 0.1f, 0.1f, 0.8f, 0.3f };
    WaveShape waveShape = WaveShape::Sine;

    double currentAngle = 0.0;
    double angleDelta = 0.0;
    float level = 0.0f;

    juce::dsp::StateVariableTPTFilter<float> filter;
    bool filterPrepared = false;
    bool filterActive = false;

    float computeSample (double angle) const;
};

} // namespace juzi
