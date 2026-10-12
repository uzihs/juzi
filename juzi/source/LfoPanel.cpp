#include "../include/EditorPanels.h"
#include "../include/EditorPanelHelpers.h"
#include "../include/PluginProcessor.h"
#include "../include/Parameters.h"
#include "../include/JuziLookAndFeel.h"

#include <cmath>

namespace juzi
{

LfoPanel::LfoPanel (PluginProcessor& processor) : processorRef (processor)
{
    for (size_t l = 0; l < numLfos; ++l)
    {
        auto& controls = lfoControls[l];
        controls.titleLabel.setText ("LFO " + juce::String (l + 1), juce::dontSendNotification);
        controls.titleLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        controls.titleLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (controls.titleLabel);

        editor_detail::setupRotarySlider (*this, controls.rateSlider, controls.rateLabel, "Rate", processorRef.apvts,
                                          Parameters::lfoRateId (static_cast<int> (l)), controls.rateAttachment);
        controls.rateSlider.setTextValueSuffix (" Hz");
        editor_detail::setupRotarySlider (*this, controls.depthSlider, controls.depthLabel, "Depth",
                                          processorRef.apvts, Parameters::lfoDepthId (static_cast<int> (l)),
                                          controls.depthAttachment);

        controls.shapeLabel.setText ("Shape", juce::dontSendNotification);
        controls.shapeLabel.setFont (juce::FontOptions (12.0f));
        controls.shapeLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (controls.shapeLabel);

        for (size_t i = 0; i < controls.shapeButtons.size (); ++i)
        {
            controls.shapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
            controls.shapeButtons[i].setRadioGroupId (lfoShapeRadioGroupId + static_cast<int> (l));
            controls.shapeButtons[i].onClick = [this, l, i]
            {
                lfoControls[l].shapeButtons[i].setToggleState (true, juce::dontSendNotification);
                lfoControls[l].shapeParamAttachment->setValueAsCompleteGesture (static_cast<float> (i));
            };
            addAndMakeVisible (controls.shapeButtons[i]);
        }

        controls.shapeParamAttachment = std::make_unique<juce::ParameterAttachment> (
            *processorRef.apvts.getParameter (Parameters::lfoShapeId (static_cast<int> (l))),
            [this, l] (float newValue)
            {
                const auto index = static_cast<int> (std::round (newValue));
                for (size_t i = 0; i < lfoControls[l].shapeButtons.size (); ++i)
                    lfoControls[l].shapeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                                   juce::dontSendNotification);
            },
            nullptr);
        controls.shapeParamAttachment->sendInitialUpdate ();

        controls.visualiser.setColours (JuziLookAndFeel::bgPanel, JuziLookAndFeel::highlight);
        controls.visualiser.setBufferSize (512);
        addAndMakeVisible (controls.visualiser);
        processorRef.lfoVisualisers[l].store (&controls.visualiser);
    }
}

LfoPanel::~LfoPanel ()
{
    for (auto& visualiser : processorRef.lfoVisualisers)
        visualiser.store (nullptr);
}

void LfoPanel::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds ().reduced (2);
    const auto knobColumnWidth = area.getWidth () * 3 / 10;
    const auto shapeButtonHeight = static_cast<int> (waveShapeNames.size ()) * 20;
    const auto controlHeight = juce::jmax (knobColumnWidth + 14, shapeButtonHeight);
    const auto sectionHeight = 28 + 4 + 45 + 4 + 14 + controlHeight;
    constexpr auto lfoGap = 12;

    g.setColour (JuziLookAndFeel::divider);
    for (size_t i = 1; i < numLfos; ++i)
    {
        const auto dividerY =
            area.getY () + static_cast<int> (i) * sectionHeight + (static_cast<int> (i) - 1) * lfoGap + lfoGap / 2;
        g.drawHorizontalLine (dividerY, static_cast<float> (area.getX () + 2),
                              static_cast<float> (area.getRight () - 2));
    }

    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (26, 4.0f, static_cast<float> (getWidth () - 4));
}

void LfoPanel::resized ()
{
    auto area = getLocalBounds ().reduced (4);
    lfoControls[0].titleLabel.setBounds (area.removeFromTop (28));
    area.removeFromTop (4);

    const auto knobColumnWidth = area.getWidth () * 3 / 10;
    constexpr auto titleHeight = 18;
    constexpr auto labelHeight = 14;
    const auto sliderHeight = knobColumnWidth + 14;

    for (size_t l = 0; l < numLfos; ++l)
    {
        if (l > 0)
            area.removeFromTop (12);

        auto& controls = lfoControls[l];
        if (l > 0)
            controls.titleLabel.setBounds (area.removeFromTop (titleHeight));

        controls.visualiser.setBounds (area.removeFromTop (45));
        area.removeFromTop (4);

        auto labelRow = area.removeFromTop (labelHeight);
        controls.rateLabel.setBounds (labelRow.removeFromLeft (knobColumnWidth));
        controls.depthLabel.setBounds (labelRow.removeFromLeft (knobColumnWidth));
        controls.shapeLabel.setBounds (labelRow);

        const auto shapeButtonHeight = static_cast<int> (waveShapeNames.size ()) * 20;
        const auto controlHeight = juce::jmax (sliderHeight, shapeButtonHeight);
        auto controlRow = area.removeFromTop (controlHeight);
        controls.rateSlider.setBounds (controlRow.removeFromLeft (knobColumnWidth).reduced (2, 0));
        controls.depthSlider.setBounds (controlRow.removeFromLeft (knobColumnWidth).reduced (2, 0));
        auto shapeColumn = controlRow;
        for (auto& button : controls.shapeButtons)
            button.setBounds (shapeColumn.removeFromTop (20));
    }
}

} // namespace juzi
