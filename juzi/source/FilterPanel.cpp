#include "../include/EditorPanels.h"
#include "../include/EditorPanelHelpers.h"

#include "../include/JuziLookAndFeel.h"
#include "../include/Parameters.h"

#include <cmath>

namespace juzi
{

FilterPanel::FilterPanel (juce::AudioProcessorValueTreeState& apvts)
{
    for (size_t i = 0; i < filterTypeButtons.size (); ++i)
    {
        filterTypeButtons[i].setButtonText (filterTypeNames[static_cast<int> (i)]);
        filterTypeButtons[i].setRadioGroupId (filterTypeRadioGroupId);
        filterTypeButtons[i].onClick = [this, i]
        {
            filterTypeButtons[i].setToggleState (true, juce::dontSendNotification);
            filterTypeParamAttachment->setValueAsCompleteGesture (static_cast<float> (i));
        };
        addAndMakeVisible (filterTypeButtons[i]);
    }

    filterTypeLabel.setText ("FILTER", juce::dontSendNotification);
    filterTypeLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    filterTypeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (filterTypeLabel);

    filterTypeParamAttachment = std::make_unique<juce::ParameterAttachment> (
        *apvts.getParameter (Parameters::filterTypeId),
        [this] (float newValue)
        {
            const auto index = static_cast<int> (std::round (newValue));
            for (size_t i = 0; i < filterTypeButtons.size (); ++i)
                filterTypeButtons[i].setToggleState (static_cast<int> (i) == index, juce::dontSendNotification);
        },
        nullptr);
    filterTypeParamAttachment->sendInitialUpdate ();

    cutoffSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    cutoffSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    cutoffSlider.setTextValueSuffix (" Hz");
    editor_detail::setDoubleClickDefault (cutoffSlider, apvts, Parameters::cutoffId);
    addAndMakeVisible (cutoffSlider);

    cutoffLabel.setText ("Cutoff", juce::dontSendNotification);
    cutoffLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (cutoffLabel);

    cutoffAttachment = std::make_unique<SliderAttachment> (apvts, Parameters::cutoffId, cutoffSlider);
}

void FilterPanel::paint (juce::Graphics& g)
{
    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (26, 4.0f, static_cast<float> (getWidth () - 4));
}

void FilterPanel::resized ()
{
    auto filterColumn = getLocalBounds ().reduced (4);
    filterTypeLabel.setBounds (filterColumn.removeFromTop (28));
    filterColumn.removeFromTop (4);
    for (auto& button : filterTypeButtons)
        button.setBounds (filterColumn.removeFromTop (24));

    filterColumn.removeFromTop (8);
    cutoffLabel.setBounds (filterColumn.removeFromTop (14));
    const auto cutoffSize = filterColumn.getWidth ();
    cutoffSlider.setBounds (filterColumn.removeFromTop (cutoffSize));
}

} // namespace juzi
