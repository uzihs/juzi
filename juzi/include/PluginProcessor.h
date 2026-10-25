#pragma once

#include "Parameters.h"
#include "Oscillator.h"
#include "PresetManager.h"
#include "VisualisationBuffer.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>

namespace juzi
{

struct PluginProcessorTestAccess;
class SynthVoice;

class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor ();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources () override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor () override;
    bool hasEditor () const override;

    const juce::String getName () const override;

    bool acceptsMidi () const override;
    bool producesMidi () const override;
    bool isMidiEffect () const override;
    double getTailLengthSeconds () const override;

    int getNumPrograms () override;
    int getCurrentProgram () override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::MidiKeyboardState keyboardState;
    juce::AudioProcessorValueTreeState apvts;
    Parameters parameters;
    PresetManager presetManager;

    // Processor-owned queues remain valid when the editor is closed during playback.
    VisualisationBuffer oscDisplaySamples;
    std::array<VisualisationBuffer, numLfos> lfoDisplaySamples;
    // Normalised phase of each LFO display oscillator at the end of the last block.
    std::array<std::atomic<float>, numLfos> lfoDisplayPhase{};
    static_assert (std::atomic<float>::is_always_lock_free);

private:
    class HeadroomSynthesiser final : public juce::Synthesiser
    {
    public:
        explicit HeadroomSynthesiser (PluginProcessor& owner);

        void noteOn (int midiChannel, int midiNoteNumber, float velocity) override;
        void handleController (int midiChannel, int controllerNumber, int controllerValue) override;

    protected:
        using juce::Synthesiser::renderVoices;
        void renderVoices (juce::AudioBuffer<float>& outputAudio, int startSample, int numSamples) override;
        juce::SynthesiserVoice* findVoiceToSteal (juce::SynthesiserSound* soundToPlay, int midiChannel,
                                                  int midiNoteNumber) const override;

    private:
        PluginProcessor& owner;
        // The base class only forwards controllers to sounding voices, so new notes take the
        // channel's mod wheel position from here.
        std::array<int, 16> modWheelPositions{};
    };

    friend struct PluginProcessorTestAccess;

    HeadroomSynthesiser synthesiser;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> polyphonyHeadroom;
    std::vector<int> activeVoiceCounts;
    std::vector<float> activeVoiceGains;
    int previousActiveVoiceCount = 0;
    float sourceLevelBound = 0.0f;
    juce::SmoothedValue<float> outputGain{0.8f};

    // Typed, non-owning pointers to the voices owned by synthesiser, filled once in the constructor.
    std::vector<SynthVoice*> voices;

    // Dedicated oscillators for LFO waveform display (run on audio thread, no synthesis),
    // to avoid contention with the synth voices' oscillators which may have more complex state (e.g., filter cutoff
    // modulation).
    std::array<Oscillator, numLfos> displayOscillators;

    // Pre-allocated to avoid heap allocation on the audio thread
    juce::AudioBuffer<float> lfoDisplayBuf;

    float outputLimiterGain = 1.0f;
    float outputLimiterReleaseCoefficient = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

} // namespace juzi
