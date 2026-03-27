#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "JuziLookAndFeel.h"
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
    };
    std::array<AdsrControls, numAdsrs> adsrControls;

    // Mod matrix strip
    juce::Label modMatrixLabel;
    std::array<juce::Label, numModDests>  modDestHeaders;
    std::array<juce::Label, numAdsrs>     modSourceRowLabels;
    std::array<std::array<juce::Slider, numModDests>, numAdsrs>                       modSliders;
    std::array<std::array<std::unique_ptr<SliderAttachment>, numModDests>, numAdsrs>  modAttachments;

    void setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

} // namespace juzi
