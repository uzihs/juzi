#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "juzi_consts.h"
#include "JuziLookAndFeel.h"
#include "WaveformDisplay.h"
#include "AdsrDisplay.h"
#include <array>

namespace juzi
{

class PluginProcessor;
class ControlsPanel;
class ModMatrixPanel;
struct PluginEditorTestAccess;

class PluginEditor final : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PluginEditor (PluginProcessor& processor);
    ~PluginEditor () override;

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;
    friend class ControlsPanel;
    friend class ModMatrixPanel;

    PluginProcessor& processorRef;
    JuziLookAndFeel lookAndFeel;

    juce::Label versionLabel;
    juce::MidiKeyboardComponent keyboardComponent;

    // Preset bar
    juce::TextButton prevPresetButton{"<"};
    juce::TextButton nextPresetButton{">"};
    juce::TextButton savePresetButton{"Save"};
    juce::ComboBox presetCombo;

    void changeListenerCallback (juce::ChangeBroadcaster* source) override;
    void refreshPresetCombo ();
    void promptSavePreset ();

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    // Oscillator controls (shape radio buttons + level slider), one per oscillator
    struct OscControls
    {
        std::array<juce::ToggleButton, 4> shapeButtons;
        juce::Label shapeLabel;
        std::unique_ptr<juce::ParameterAttachment> shapeAttachment;
        juce::Slider levelSlider;
        juce::Label levelLabel;
        std::unique_ptr<SliderAttachment> levelAttachment;
    };
    static constexpr int oscShapeRadioGroupBase = 1001;
    std::array<OscControls, numOscs> oscControls;

    // Noise column (level only)
    juce::Label noiseLabel;
    juce::Slider noiseLevelSlider;
    juce::Label noiseLevelLabel;
    std::unique_ptr<SliderAttachment> noiseLevelAttachment;

    // Output volume knob
    juce::Slider outputVolumeKnob;
    juce::Label outputVolumeLabel;
    std::unique_ptr<SliderAttachment> outputVolumeAttachment;

    // Filter column
    static constexpr int filterTypeRadioGroupId = 2001;
    std::array<juce::ToggleButton, 4> filterTypeButtons;
    juce::Label filterTypeLabel;
    std::unique_ptr<juce::ParameterAttachment> filterTypeParamAttachment;

    juce::Slider cutoffSlider;
    juce::Label cutoffLabel;

    std::unique_ptr<SliderAttachment> cutoffAttachment;

    // ADSR columns
    struct AdsrControls
    {
        juce::Label titleLabel;
        juce::Slider attackSlider, decaySlider, sustainSlider, releaseSlider;
        juce::Label attackLabel, decayLabel, sustainLabel, releaseLabel;
        std::unique_ptr<SliderAttachment> attackAttachment, decayAttachment, sustainAttachment, releaseAttachment;
        AdsrDisplay display;
    };
    std::array<AdsrControls, numAdsrs> adsrControls;

    // LFO controls
    struct LfoControls
    {
        juce::Label titleLabel;
        juce::Slider rateSlider, depthSlider;
        juce::Label rateLabel, depthLabel;
        std::unique_ptr<SliderAttachment> rateAttachment, depthAttachment;

        std::array<juce::ToggleButton, 4> shapeButtons;
        juce::Label shapeLabel;
        std::unique_ptr<juce::ParameterAttachment> shapeParamAttachment;

        juce::AudioVisualiserComponent visualiser{1};
    };
    static constexpr int lfoShapeRadioGroupId = 1100;
    std::array<LfoControls, numLfos> lfoControls;

    struct ManualTestHelper
    {
        juce::TextButton button;
        std::array<int, 4> activeNotes{};
        size_t activeNoteCount = 0;
        size_t step = 0;
        double nextStepTimeMs = 0.0;
    };
    std::array<ManualTestHelper, 2> manualTestHelpers;
    juce::Slider manualTestRateSlider;
    juce::Label manualTestRateLabel;

    // Waveform displays
    WaveformDisplay oscVisualiser;

    // Mod matrix strip (sources = ADSRs + LFOs)
    juce::Label modMatrixLabel;
    std::array<juce::Label, numModDests> modDestHeaders;
    std::array<juce::Label, numModSources> modSourceRowLabels;
    std::array<std::array<juce::Slider, numModDests>, numModSources> modSliders;
    std::array<std::array<std::unique_ptr<SliderAttachment>, numModDests>, numModSources> modAttachments;

    std::unique_ptr<ControlsPanel> controlsPanel;
    std::unique_ptr<ModMatrixPanel> modMatrixPanel;

    void setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text,
                      juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                      std::unique_ptr<SliderAttachment>& attachment);
    void updateManualTestHelpers (double nowMs);
    void stopManualTestHelper (ManualTestHelper& helper);
    void updateAdsrDisplay (size_t index);
    void timerCallback () override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

} // namespace juzi
