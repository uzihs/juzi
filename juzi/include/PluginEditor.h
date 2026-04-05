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

class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor& processor);
    ~PluginEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    PluginProcessor& processorRef;
    JuziLookAndFeel lookAndFeel;

    juce::Label versionLabel;
    juce::MidiKeyboardComponent keyboardComponent;

    // Wave shape column
    static constexpr int waveShapeRadioGroupId = 1001;
    std::array<juce::ToggleButton, 4> waveShapeButtons;
    juce::Label waveShapeLabel;
    std::unique_ptr<juce::ParameterAttachment> waveShapeParamAttachment;

    // Filter column
    static constexpr int filterTypeRadioGroupId = 1002;
    std::array<juce::ToggleButton, 4> filterTypeButtons;
    juce::Label filterTypeLabel;
    std::unique_ptr<juce::ParameterAttachment> filterTypeParamAttachment;

    juce::Slider cutoffSlider;
    juce::Label  cutoffLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> cutoffAttachment;

    // ADSR columns
    struct AdsrControls
    {
        juce::Label titleLabel;
        juce::Slider attackSlider, decaySlider, sustainSlider, releaseSlider;
        juce::Label  attackLabel,  decayLabel,  sustainLabel,  releaseLabel;
        std::unique_ptr<SliderAttachment> attackAttachment, decayAttachment,
                                          sustainAttachment, releaseAttachment;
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
    };
    static constexpr int lfoShapeRadioGroupId = 1100;
    std::array<LfoControls, numLfos> lfoControls;

    // Waveform displays
    WaveformDisplay oscVisualiser;
    static_assert (numLfos == 2, "Update lfoVisualisers brace-initializer in PluginEditor.h when numLfos changes");
    std::array<juce::AudioVisualiserComponent, numLfos> lfoVisualisers { { { 1 }, { 1 } } };

    // Mod matrix strip (sources = ADSRs + LFOs)
    juce::Label modMatrixLabel;
    std::array<juce::Label, numModDests>       modDestHeaders;
    std::array<juce::Label, numModSources>     modSourceRowLabels;
    std::array<std::array<juce::Slider, numModDests>, numModSources>                       modSliders;
    std::array<std::array<std::unique_ptr<SliderAttachment>, numModDests>, numModSources>  modAttachments;

    void setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text,
                      juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                      std::unique_ptr<SliderAttachment>& attachment);
    void updateAdsrDisplay (size_t index);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

} // namespace juzi
