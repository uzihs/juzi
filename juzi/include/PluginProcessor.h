#pragma once

#include "Parameters.h"
#include "Oscillator.h"
#include "WaveformDisplay.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace juzi
{

class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::MidiKeyboardState keyboardState;
    juce::AudioProcessorValueTreeState apvts;
    Parameters parameters;

    // Waveform visualiser hooks (set/cleared by PluginEditor).
    // Thread-safety note: relies on the host stopping/suspending the audio thread before
    // destroying the editor. Pointers are cleared in ~PluginEditor() before members are destroyed.
    // JW: PluginProcessor should not reference GUI objects because that makes Processor and Editor depend on each other (coupling). The Editor should depend on the Processor.
    // See the complete tremolo audio plugin project for an example implementation of retreiving samples from the Processor.
    std::atomic<WaveformDisplay*> oscVisualiser { nullptr };
    std::array<std::atomic<juce::AudioVisualiserComponent*>, numLfos> lfoVisualisers {};

private:
    juce::Synthesiser synthesiser;

    // JW: This seems a bit out of context. Either move it to juzi_const.h or to where it's used. `auto` could be used here as well.
    static constexpr auto numVoices = 8;

    // Dedicated oscillators for LFO waveform display (run on audio thread, no synthesis),
    // to avoid contention with the synth voices' oscillators which may have more complex state (e.g., filter cutoff modulation).
    std::array<Oscillator, numLfos> displayOscillators;

    // Pre-allocated to avoid heap allocation on the audio thread
    juce::AudioBuffer<float> lfoDisplayBuf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

} // namespace juzi
