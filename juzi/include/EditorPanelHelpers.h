#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

namespace juzi::editor_detail
{

using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

inline void setDoubleClickDefault (juce::Slider& slider, juce::AudioProcessorValueTreeState& state,
                                   const juce::String& parameterId)
{
    auto* parameter = state.getParameter (parameterId);
    jassert (parameter != nullptr);

    if (parameter != nullptr)
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue ()));
}

inline void setupRotarySlider (juce::Component& owner, juce::Slider& slider, juce::Label& label,
                               const juce::String& text, juce::AudioProcessorValueTreeState& apvts,
                               const juce::String& parameterId, std::unique_ptr<SliderAttachment>& attachment)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14);
    setDoubleClickDefault (slider, apvts, parameterId);
    owner.addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    owner.addAndMakeVisible (label);

    attachment = std::make_unique<SliderAttachment> (apvts, parameterId, slider);
}

} // namespace juzi::editor_detail
