#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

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

static constexpr size_t numAdsrs = 2;

enum class ModDest
{
    Vca = 0,
    Filter
};

static constexpr size_t numModDests = 2;
static constexpr size_t numLfos = 1;
static constexpr size_t numModSources = numAdsrs + numLfos;

inline const juce::StringArray modDestNames { "VCA", "Filter" };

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

    void setAdsrParameters (size_t index, const juce::ADSR::Parameters& params);
    void setModAmounts (const std::array<std::array<float, numModDests>, numAdsrs>& amounts);
    void setWaveShape (WaveShape shape);
    void setFilterType (FilterType type);
    void setCutoffFrequency (float frequencyHz);
    void prepareFilter (double sampleRate, int samplesPerBlock);

    void setLfoRate (size_t index, float rateHz);
    void setLfoDepth (size_t index, float depth);
    void setLfoShape (size_t index, WaveShape shape);
    void setLfoModAmounts (const std::array<std::array<float, numModDests>, numLfos>& amounts);

private:
    std::array<juce::ADSR, numAdsrs> adsrs;
    std::array<juce::ADSR::Parameters, numAdsrs> adsrParams {{
        { 0.1f, 0.1f, 0.8f, 0.3f },
        { 0.1f, 0.1f, 0.8f, 0.3f }
    }};

    std::array<std::array<float, numModDests>, numAdsrs> modAmounts {{
        {{ 1.0f, 0.0f }},
        {{ 0.0f, 0.0f }}
    }};

    WaveShape waveShape = WaveShape::Sine;

    double currentAngle = 0.0;
    double angleDelta = 0.0;
    float level = 0.0f;

    juce::dsp::StateVariableTPTFilter<float> filter;
    bool filterPrepared = false;
    bool filterActive = false;
    float baseCutoffHz = 20000.0f;

    struct LfoState
    {
        double phase = 0.0;
        float rate = 1.0f;
        float depth = 0.0f;
        WaveShape shape = WaveShape::Sine;
    };
    std::array<LfoState, numLfos> lfos;
    std::array<std::array<float, numModDests>, numLfos> lfoModAmounts {{{ 0.0f, 0.0f }}};

    static float computeWaveform (double angle, WaveShape shape);
    float computeSample (double angle) const;
};

} // namespace juzi
