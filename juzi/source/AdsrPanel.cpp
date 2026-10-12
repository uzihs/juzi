#include "../include/EditorPanels.h"
#include "../include/EditorPanelHelpers.h"
#include "../include/Parameters.h"
#include "../include/JuziLookAndFeel.h"

namespace juzi
{

AdsrPanel::AdsrPanel (juce::AudioProcessorValueTreeState& apvts)
{
    for (size_t e = 0; e < numAdsrs; ++e)
    {
        auto& controls = adsrControls[e];
        controls.titleLabel.setText ("ADSR " + juce::String (e + 1), juce::dontSendNotification);
        controls.titleLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        controls.titleLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (controls.titleLabel);

        editor_detail::setupRotarySlider (*this, controls.attackSlider, controls.attackLabel, "Attack", apvts,
                                          Parameters::attackId (static_cast<int> (e)), controls.attackAttachment);
        editor_detail::setupRotarySlider (*this, controls.decaySlider, controls.decayLabel, "Decay", apvts,
                                          Parameters::decayId (static_cast<int> (e)), controls.decayAttachment);
        editor_detail::setupRotarySlider (*this, controls.sustainSlider, controls.sustainLabel, "Sustain", apvts,
                                          Parameters::sustainId (static_cast<int> (e)), controls.sustainAttachment);
        editor_detail::setupRotarySlider (*this, controls.releaseSlider, controls.releaseLabel, "Release", apvts,
                                          Parameters::releaseId (static_cast<int> (e)), controls.releaseAttachment);

        controls.attackSlider.onValueChange = [this, e] { updateDisplay (e); };
        controls.decaySlider.onValueChange = [this, e] { updateDisplay (e); };
        controls.sustainSlider.onValueChange = [this, e] { updateDisplay (e); };
        controls.releaseSlider.onValueChange = [this, e] { updateDisplay (e); };
        addAndMakeVisible (controls.display);
        updateDisplay (e);
    }
}

void AdsrPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds ().reduced (2);
    const auto knobColumnWidth = (area.getWidth () - 4) / 4;
    constexpr auto adsrGap = 12;
    const auto sectionHeight = 28 + 4 + 50 + 3 + 14 + (knobColumnWidth + 14);

    g.setColour (JuziLookAndFeel::divider);
    for (size_t i = 1; i < numAdsrs; ++i)
    {
        const auto dividerY = area.getY () + static_cast<int> (i) * sectionHeight +
                              (static_cast<int> (i) - 1) * adsrGap + adsrGap / 2;
        g.drawHorizontalLine (dividerY, static_cast<float> (area.getX () + 2),
                              static_cast<float> (area.getRight () - 2));
    }

    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (26, 4.0f, static_cast<float> (getWidth () - 4));
}

void AdsrPanel::resized ()
{
    auto area = getLocalBounds ().reduced (4);
    adsrControls[0].titleLabel.setBounds (area.removeFromTop (28));
    area.removeFromTop (4);
    const auto knobColumnWidth = area.getWidth () / 4;
    constexpr auto titleHeight = 18;
    constexpr auto labelHeight = 14;
    const auto sliderHeight = knobColumnWidth + 14;

    for (size_t e = 0; e < numAdsrs; ++e)
    {
        if (e > 0)
            area.removeFromTop (12);

        auto& controls = adsrControls[e];
        if (e > 0)
            controls.titleLabel.setBounds (area.removeFromTop (titleHeight));

        controls.display.setBounds (area.removeFromTop (50));
        area.removeFromTop (3);

        auto labelRow = area.removeFromTop (labelHeight);
        auto sliderArea = area.removeFromTop (sliderHeight);
        const auto labelWidth = labelRow.getWidth () / 4;

        controls.attackLabel.setBounds (labelRow.removeFromLeft (labelWidth));
        controls.decayLabel.setBounds (labelRow.removeFromLeft (labelWidth));
        controls.sustainLabel.setBounds (labelRow.removeFromLeft (labelWidth));
        controls.releaseLabel.setBounds (labelRow.removeFromLeft (labelWidth));

        controls.attackSlider.setBounds (sliderArea.removeFromLeft (knobColumnWidth).reduced (2, 0));
        controls.decaySlider.setBounds (sliderArea.removeFromLeft (knobColumnWidth).reduced (2, 0));
        controls.sustainSlider.setBounds (sliderArea.removeFromLeft (knobColumnWidth).reduced (2, 0));
        controls.releaseSlider.setBounds (sliderArea.removeFromLeft (knobColumnWidth).reduced (2, 0));
    }
}

void AdsrPanel::updateDisplay (size_t index)
{
    auto& controls = adsrControls[index];
    controls.display.setParameters (static_cast<float> (controls.attackSlider.getValue ()),
                                    static_cast<float> (controls.decaySlider.getValue ()),
                                    static_cast<float> (controls.sustainSlider.getValue ()),
                                    static_cast<float> (controls.releaseSlider.getValue ()));
}

} // namespace juzi
