#include "../include/EditorPanels.h"
#include "../include/EditorPanelHelpers.h"
#include "../include/Parameters.h"
#include "../include/JuziLookAndFeel.h"

#include <cmath>

namespace juzi
{

ModMatrixPanel::ModMatrixPanel (juce::AudioProcessorValueTreeState& apvts)
{
    modMatrixLabel.setText ("MOD MATRIX", juce::dontSendNotification);
    modMatrixLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    modMatrixLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (modMatrixLabel);

    for (size_t d = 0; d < numModDests; ++d)
    {
        modDestHeaders[d].setText (modDestNames[static_cast<int> (d)], juce::dontSendNotification);
        modDestHeaders[d].setFont (juce::FontOptions (12.0f, juce::Font::bold));
        modDestHeaders[d].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (modDestHeaders[d]);
    }

    for (size_t e = 0; e < numModSources; ++e)
    {
        modSourceRowLabels[e].setText (modSourceNames[static_cast<int> (e)], juce::dontSendNotification);
        modSourceRowLabels[e].setFont (juce::FontOptions (12.0f));
        modSourceRowLabels[e].setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (modSourceRowLabels[e]);

        for (size_t d = 0; d < numModDests; ++d)
        {
            auto& slider = modSliders[e][d];
            const auto parameterId = Parameters::modId (static_cast<int> (e), static_cast<int> (d));
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 40, 14);
            editor_detail::setDoubleClickDefault (slider, apvts, parameterId);
            slider.textFromValueFunction = [] (double value)
            { return juce::String (std::fpclassify (value) == FP_ZERO ? 0.0 : value, 2); };
            addAndMakeVisible (slider);

            modAttachments[e][d] = std::make_unique<SliderAttachment> (apvts, parameterId, slider);
        }
    }
}

void ModMatrixPanel::paint (juce::Graphics& g)
{
    auto panelBounds = getLocalBounds ();
    panelBounds.removeFromLeft (4);
    g.setColour (JuziLookAndFeel::divider);
    g.drawRoundedRectangle (panelBounds.toFloat (), 6.0f, 1.5f);

    const auto headerY = getLocalBounds ().getY () + 30;
    const auto inner = getLocalBounds ().reduced (6);
    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (headerY, static_cast<float> (inner.getX () + 4),
                          static_cast<float> (inner.getRight () - 4));
}

void ModMatrixPanel::resized ()
{
    auto inner = getLocalBounds ().reduced (6);
    modMatrixLabel.setBounds (inner.removeFromTop (28));

    inner.removeFromTop (8);

    constexpr auto rowLabelWidth = 40;
    constexpr auto knobSize = 50;
    auto headerRow = inner.removeFromTop (20);
    headerRow.removeFromLeft (rowLabelWidth);
    for (size_t d = 0; d < numModDests; ++d)
        modDestHeaders[d].setBounds (headerRow.removeFromLeft (knobSize));

    inner.removeFromTop (4);
    for (size_t e = 0; e < numModSources; ++e)
    {
        auto row = inner.removeFromTop (knobSize);
        modSourceRowLabels[e].setBounds (row.removeFromLeft (rowLabelWidth).withHeight (knobSize));
        for (size_t d = 0; d < numModDests; ++d)
            modSliders[e][d].setBounds (row.removeFromLeft (knobSize));
        inner.removeFromTop (4);
    }
}

} // namespace juzi
