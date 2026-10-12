#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "AdsrDisplay.h"
#include "juzi_consts.h"

#include <array>
#include <memory>

namespace juzi
{

class PluginProcessor;
struct PluginEditorTestAccess;

class SourceMixerPanel final : public juce::Component
{
public:
    explicit SourceMixerPanel (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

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

    juce::Label noiseLabel;
    juce::Slider noiseLevelSlider;
    juce::Label noiseLevelLabel;
    std::unique_ptr<SliderAttachment> noiseLevelAttachment;

    juce::Slider outputVolumeKnob;
    juce::Label outputVolumeLabel;
    std::unique_ptr<SliderAttachment> outputVolumeAttachment;
    int outputVolumeDividerY = 0;
};

class FilterPanel final : public juce::Component
{
public:
    explicit FilterPanel (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    static constexpr int filterTypeRadioGroupId = 2001;
    std::array<juce::ToggleButton, 4> filterTypeButtons;
    juce::Label filterTypeLabel;
    std::unique_ptr<juce::ParameterAttachment> filterTypeParamAttachment;

    juce::Slider cutoffSlider;
    juce::Label cutoffLabel;
    std::unique_ptr<SliderAttachment> cutoffAttachment;
};

class AdsrPanel final : public juce::Component
{
public:
    explicit AdsrPanel (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct AdsrControls
    {
        juce::Label titleLabel;
        juce::Slider attackSlider, decaySlider, sustainSlider, releaseSlider;
        juce::Label attackLabel, decayLabel, sustainLabel, releaseLabel;
        std::unique_ptr<SliderAttachment> attackAttachment, decayAttachment, sustainAttachment, releaseAttachment;
        AdsrDisplay display;
    };

    std::array<AdsrControls, numAdsrs> adsrControls;

    void updateDisplay (size_t index);
};

class LfoPanel final : public juce::Component
{
public:
    explicit LfoPanel (PluginProcessor& processor);
    ~LfoPanel () override;

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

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
    PluginProcessor& processorRef;
    std::array<LfoControls, numLfos> lfoControls;
};

class ModMatrixPanel final : public juce::Component
{
public:
    explicit ModMatrixPanel (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    friend struct PluginEditorTestAccess;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    juce::Label modMatrixLabel;
    std::array<juce::Label, numModDests> modDestHeaders;
    std::array<juce::Label, numModSources> modSourceRowLabels;
    std::array<std::array<juce::Slider, numModDests>, numModSources> modSliders;
    std::array<std::array<std::unique_ptr<SliderAttachment>, numModDests>, numModSources> modAttachments;
};

} // namespace juzi
