#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "juzi_consts.h"
#include "JuziLookAndFeel.h"
#include "EditorComponents.h"
#include "WaveformDisplay.h"
#include "AdsrDisplay.h"
#include "PlayMidiConnection.h"
#include <array>

namespace juzi
{

class PluginProcessor;
struct PluginEditorTestAccess;

class PluginEditor final : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    static constexpr int editorWidth = 1100;
    static constexpr int editorHeight = 820;

    explicit PluginEditor (PluginProcessor& processor);
    ~PluginEditor () override;

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;

    using SliderAttachment = juce::SliderParameterAttachment;
    using SegmentButtons = std::array<SegmentButton, 4>;

    PluginProcessor& processorRef;
    std::unique_ptr<PlayMidiConnection> midiConnection;
    JuziLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow{this, 700};

    // Header
    juce::Label logoLabel;
    juce::Label versionLabel;
    juce::TextButton prevPresetButton;
    juce::TextButton nextPresetButton;
    juce::TextButton savePresetButton{"Save"};
    juce::ComboBox presetCombo;
    juce::Label outputVolumeLabel;
    juce::Slider outputVolumeKnob;
    std::unique_ptr<SliderAttachment> outputVolumeAttachment;

    void changeListenerCallback (juce::ChangeBroadcaster* source) override;
    void refreshPresetCombo ();
    void promptSavePreset ();

    // Sources
    struct OscControls
    {
        SectionPanel section;
        SegmentButtons shapeButtons;
        std::unique_ptr<juce::ParameterAttachment> shapeAttachment;
        WaveShapePreview preview{2.0};
        juce::Slider levelSlider;
        juce::Label levelLabel;
        std::unique_ptr<SliderAttachment> levelAttachment;
    };
    std::array<OscControls, numOscs> oscControls;

    SectionPanel noiseSection;
    juce::Slider noiseLevelSlider;
    juce::Label noiseLevelLabel;
    std::unique_ptr<SliderAttachment> noiseLevelAttachment;

    SectionPanel filterSection;
    SegmentButtons filterTypeButtons;
    std::unique_ptr<juce::ParameterAttachment> filterTypeParamAttachment;
    juce::Slider cutoffSlider;
    juce::Label cutoffLabel;
    std::unique_ptr<SliderAttachment> cutoffAttachment;
    FilterResponseDisplay filterResponse;

    // Modulators
    struct AdsrControls
    {
        SectionPanel section;
        AdsrDisplay display;
        juce::Slider attackSlider, decaySlider, sustainSlider, releaseSlider;
        juce::Label attackLabel, decayLabel, sustainLabel, releaseLabel;
        std::unique_ptr<SliderAttachment> attackAttachment, decayAttachment, sustainAttachment, releaseAttachment;
    };
    std::array<AdsrControls, numAdsrs> adsrControls;

    struct LfoControls
    {
        SectionPanel section;
        SegmentButtons shapeButtons;
        std::unique_ptr<juce::ParameterAttachment> shapeParamAttachment;
        WaveShapePreview display{1.5};
        juce::Slider rateSlider, depthSlider;
        juce::Label rateLabel, depthLabel;
        std::unique_ptr<SliderAttachment> rateAttachment, depthAttachment;
    };
    std::array<LfoControls, numLfos> lfoControls;

    // Routing and output
    SectionPanel modSection;
    std::array<juce::Label, numModDests> modDestHeaders;
    std::array<juce::Label, numModSources> modSourceRowLabels;
    std::array<std::array<juce::Slider, numModDests>, numModSources> modSliders;
    std::array<std::array<std::unique_ptr<SliderAttachment>, numModDests>, numModSources> modAttachments;

    SectionPanel scopeSection;
    WaveformDisplay oscVisualiser;

    // Keyboard row
    juce::Slider pitchWheel, modWheel;
    juce::Label pitchWheelLabel, modWheelLabel;
    juce::Label octaveLabel;
    juce::TextButton octaveDownButton;
    juce::TextButton octaveUpButton;
    juce::Label octaveRangeLabel;
    juce::MidiKeyboardComponent keyboardComponent;
    int lowestVisibleKey = 36;
    int helpersDividerX = 0;

    struct ManualTestHelper
    {
        juce::TextButton button;
        std::array<int, 4> activeNotes{};
        size_t activeNoteCount = 0;
        size_t step = 0;
        double nextStepTimeMs = 0.0;
    };
    juce::Label manualTestHelpersLabel;
    std::array<ManualTestHelper, 2> manualTestHelpers;
    juce::Slider manualTestRateSlider;
    juce::Label manualTestRateLabel;

    void setupKnob (juce::Component& parent, juce::Slider& slider, juce::Label& label, const juce::String& text,
                    juce::Colour colour, juce::RangedAudioParameter& parameter,
                    std::unique_ptr<SliderAttachment>& attachment);
    void setupChoice (juce::Component& parent, SegmentButtons& buttons, juce::Colour colour,
                      juce::RangedAudioParameter& parameter, std::unique_ptr<juce::ParameterAttachment>& attachment,
                      std::function<void (int)> onChoiceChanged);
    void setupHeader ();
    void setupSources ();
    void setupModulators ();
    void setupModMatrix ();
    void setupKeyboardRow ();

    void shiftOctave (int octaves);
    void updatePerformanceWheels ();
    void updateManualTestHelpers (double nowMs);
    void stopManualTestHelper (ManualTestHelper& helper);
    void updateAdsrDisplay (size_t index);
    void updateFilterResponse ();
    void timerCallback () override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

} // namespace juzi
