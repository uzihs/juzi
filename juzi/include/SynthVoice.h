#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "juzi_consts.h"
#include "Oscillator.h"
#include "Lfo.h"

namespace juzi
{

class SynthVoice final : public juce::SynthesiserVoice
{
public:
    using juce::SynthesiserVoice::renderNextBlock;

    bool canPlaySound (juce::SynthesiserSound* sound) override;

    void startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound* sound,
                    int currentPitchWheelPosition) override;

    void stopNote (float velocity, bool allowTailOff) override;

    void pitchWheelMoved (int newPitchWheelValue) override;
    void controllerMoved (int controllerNumber, int newControllerValue) override;

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) override;

    void setAdsrParameters (size_t index, const juce::ADSR::Parameters& params);
    void setModAmounts (const std::array<std::array<float, numModDests>, numModSources>& amounts);
    void setOscWaveShape (size_t index, WaveShape shape);
    void setMixLevels (float osc1, float osc2, float noise);
    void setFilterType (FilterType type);
    void setCutoffFrequency (float frequencyHz);
    void prepareFilter (double sampleRate, int samplesPerBlock);
    void setActiveVoiceBuffers (int* countBuffer, float* gainBuffer, int startSample);
    void setPolyphonicAttackFloor (bool shouldApply);
    void setFrequency (double frequencyHz);
    void setModWheel (int controllerValue);
    float getLastOutputMagnitude () const noexcept { return lastOutputMagnitude; }
    bool hasRenderedSinceStart () const noexcept { return renderedSinceStart; }

    Lfo& getLfo (size_t index);

private:
    std::array<juce::ADSR, numAdsrs> adsrs;
    std::array<juce::ADSR::Parameters, numAdsrs> adsrParams{{{0.1f, 0.1f, 0.8f, 0.3f}, {0.1f, 0.1f, 0.8f, 0.3f}}};

    std::array<std::array<juce::SmoothedValue<float>, numModDests>, numModSources> modAmounts;

    std::array<WaveShape, numOscs> oscShapes = {WaveShape::Sine, WaveShape::Sine};
    std::array<Oscillator, numOscs> oscillators;
    std::array<juce::SmoothedValue<float>, numOscs> oscLevels{{1.0f, 0.0f}};
    juce::SmoothedValue<float> noiseLevel{0.0f};
    juce::Random noiseRandom;
    float level = 0.0f;
    float lastOutputMagnitude = 0.0f;
    bool renderedSinceStart = false;

    juce::dsp::StateVariableTPTFilter<float> filter;
    bool filterPrepared = false;
    bool filterActive = false;
    juce::SmoothedValue<float> baseCutoffHz{20000.0f};
    int* activeVoiceCountBuffer = nullptr;
    int activeVoiceCountBufferStart = 0;
    float* activeVoiceGainBuffer = nullptr;
    int activeVoiceGainBufferStart = 0;
    bool polyphonicAttackFloor = false;

    std::array<Lfo, numLfos> lfos;

    double noteFrequencyHz = 440.0;
    double pitchBendRatio = 1.0;
    juce::SmoothedValue<float> modWheel{0.0f};

    void updateOscillatorFrequencies ();
};

} // namespace juzi
