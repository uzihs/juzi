#pragma once

#include <juzi/juzi.h>

namespace juzi
{

struct PluginEditorTestAccess
{
    static auto& oscillators (PluginEditor& editor) { return editor.sourceMixerPanel.oscControls; }
    static auto& noiseSlider (PluginEditor& editor) { return editor.sourceMixerPanel.noiseLevelSlider; }
    static auto& volumeSlider (PluginEditor& editor) { return editor.sourceMixerPanel.outputVolumeKnob; }
    static auto& filterButtons (PluginEditor& editor) { return editor.filterPanel.filterTypeButtons; }
    static auto& cutoffSlider (PluginEditor& editor) { return editor.filterPanel.cutoffSlider; }
    static auto& adsrs (PluginEditor& editor) { return editor.adsrPanel.adsrControls; }
    static auto& lfos (PluginEditor& editor) { return editor.lfoPanel.lfoControls; }
    static auto& modulationSliders (PluginEditor& editor) { return editor.modMatrixPanel.modSliders; }
    static auto& modulationHeaders (PluginEditor& editor) { return editor.modMatrixPanel.modDestHeaders; }
    static auto& modulationRows (PluginEditor& editor) { return editor.modMatrixPanel.modSourceRowLabels; }
    static auto& keyboard (PluginEditor& editor) { return editor.keyboardComponent; }
    static auto& presetCombo (PluginEditor& editor) { return editor.presetCombo; }
    static auto& previousButton (PluginEditor& editor) { return editor.prevPresetButton; }
    static auto& nextButton (PluginEditor& editor) { return editor.nextPresetButton; }
    static auto& oscilloscope (PluginEditor& editor) { return editor.oscVisualiser; }
    static auto& version (PluginEditor& editor) { return editor.versionLabel; }
    static auto& filterLabel (PluginEditor& editor) { return editor.filterPanel.filterTypeLabel; }
    static auto& modulationLabel (PluginEditor& editor) { return editor.modMatrixPanel.modMatrixLabel; }
};

} // namespace juzi
