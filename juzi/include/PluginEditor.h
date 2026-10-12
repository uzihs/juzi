#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "EditorPanels.h"
#include "JuziLookAndFeel.h"
#include "WaveformDisplay.h"

namespace juzi
{

class PluginProcessor;
struct PluginEditorTestAccess;

class PluginEditor final : public juce::AudioProcessorEditor, private juce::ChangeListener
{
public:
    explicit PluginEditor (PluginProcessor& processor);
    ~PluginEditor () override;

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;

    PluginProcessor& processorRef;
    JuziLookAndFeel lookAndFeel;

    juce::Label versionLabel;
    juce::MidiKeyboardComponent keyboardComponent;

    // Preset bar
    juce::TextButton prevPresetButton{"<"};
    juce::TextButton nextPresetButton{">"};
    juce::TextButton savePresetButton{"Save"};
    juce::ComboBox presetCombo;

    SourceMixerPanel sourceMixerPanel;
    FilterPanel filterPanel;
    AdsrPanel adsrPanel;
    LfoPanel lfoPanel;
    ModMatrixPanel modMatrixPanel;

    // Waveform displays
    WaveformDisplay oscVisualiser;

    void changeListenerCallback (juce::ChangeBroadcaster* source) override;
    void refreshPresetCombo ();
    void promptSavePreset ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

} // namespace juzi
