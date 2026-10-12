#pragma once

#include "Parameters.h"
#include "Oscillator.h"
#include "PresetManager.h"
#include "AudioSampleQueue.h"
#include <juce_audio_utils/juce_audio_utils.h>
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

    // Only the message thread consumes display samples; queue lifetime is independent of the editor.
    int readOscilloscopeSamples (std::span<float> destination) { return oscilloscopeSamples.read (destination); }
    int readLfoSamples (size_t index, std::span<float> destination) { return lfoSamples.at (index).read (destination); }

private:
    friend struct PluginProcessorTestAccess;

    juce::Synthesiser synthesiser;

    // Typed, non-owning pointers to the voices owned by synthesiser, filled once in the constructor.
    std::vector<SynthVoice*> voices;

    AudioSampleQueue oscilloscopeSamples;
    std::array<AudioSampleQueue, numLfos> lfoSamples;

    // Dedicated oscillators for LFO waveform display (run on audio thread, no synthesis),
    // to avoid contention with the synth voices' oscillators which may have more complex state (e.g., filter cutoff
    // modulation).
    std::array<Oscillator, numLfos> displayOscillators;

    // Pre-allocated to avoid heap allocation on the audio thread
    juce::AudioBuffer<float> lfoDisplayBuf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

} // namespace juzi
