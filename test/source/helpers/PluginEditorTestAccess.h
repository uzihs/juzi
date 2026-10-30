#pragma once

#include <juzi/juzi.h>

namespace juzi
{

struct PluginEditorTestAccess
{
    static auto& oscillators (PluginEditor& editor) { return editor.oscControls; }
    static auto& noiseSlider (PluginEditor& editor) { return editor.noiseLevelSlider; }
    static auto& volumeSlider (PluginEditor& editor) { return editor.outputVolumeKnob; }
    static auto& filterButtons (PluginEditor& editor) { return editor.filterTypeButtons; }
    static auto& cutoffSlider (PluginEditor& editor) { return editor.cutoffSlider; }
    static auto& adsrs (PluginEditor& editor) { return editor.adsrControls; }
    static auto& lfos (PluginEditor& editor) { return editor.lfoControls; }
    static auto& manualTestHelpers (PluginEditor& editor) { return editor.manualTestHelpers; }
    static void updateManualTestHelpers (PluginEditor& editor)
    {
        editor.updateManualTestHelpers (juce::Time::getMillisecondCounterHiRes ());
    }
    static void updateManualTestHelpers (PluginEditor& editor, double nowMs) { editor.updateManualTestHelpers (nowMs); }
    static auto& modulationSliders (PluginEditor& editor) { return editor.modSliders; }
    static auto& modulationHeaders (PluginEditor& editor) { return editor.modDestHeaders; }
    static auto& modulationRows (PluginEditor& editor) { return editor.modSourceRowLabels; }
    static auto& keyboard (PluginEditor& editor) { return editor.keyboardComponent; }
    static auto& pitchWheel (PluginEditor& editor) { return editor.pitchWheel; }
    static auto& modWheel (PluginEditor& editor) { return editor.modWheel; }
    static auto& presetCombo (PluginEditor& editor) { return editor.presetCombo; }
    static auto& previousButton (PluginEditor& editor) { return editor.prevPresetButton; }
    static auto& nextButton (PluginEditor& editor) { return editor.nextPresetButton; }
    static auto& oscilloscope (PluginEditor& editor) { return editor.oscVisualiser; }
    static void updateVisualisers (PluginEditor& editor) { editor.timerCallback (); }
    static auto& logo (PluginEditor& editor) { return editor.logoLabel; }
    static auto& version (PluginEditor& editor) { return editor.versionLabel; }
    static auto& filterLabel (PluginEditor& editor) { return editor.filterSection.getTitleLabel (); }
    static auto& modulationLabel (PluginEditor& editor) { return editor.modSection.getTitleLabel (); }
    static auto& filterResponse (PluginEditor& editor) { return editor.filterResponse; }
    static auto& octaveDownButton (PluginEditor& editor) { return editor.octaveDownButton; }
    static auto& octaveUpButton (PluginEditor& editor) { return editor.octaveUpButton; }
    static auto& octaveRangeLabel (PluginEditor& editor) { return editor.octaveRangeLabel; }
};

} // namespace juzi
