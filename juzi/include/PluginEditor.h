#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace juzi
{

class PluginProcessor;

class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    PluginProcessor& processorRef;

    juce::Label versionLabel;
    juce::MidiKeyboardComponent keyboardComponent;

    juce::ComboBox waveShapeComboBox;
    juce::Label    waveShapeLabel;

    juce::Slider attackSlider, decaySlider, sustainSlider, releaseSlider;
    juce::Label  attackLabel,  decayLabel,  sustainLabel,  releaseLabel;

    juce::ComboBox filterTypeComboBox;
    juce::Label    filterTypeLabel;

    juce::Slider cutoffSlider;
    juce::Label  cutoffLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<ComboBoxAttachment> waveShapeAttachment;
    std::unique_ptr<ComboBoxAttachment> filterTypeAttachment;
    std::unique_ptr<SliderAttachment> attackAttachment, decayAttachment,
                                      sustainAttachment, releaseAttachment;
    std::unique_ptr<SliderAttachment> cutoffAttachment;

    void setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

} // namespace juzi
