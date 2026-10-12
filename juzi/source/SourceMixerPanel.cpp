#include "../include/EditorPanels.h"
#include "../include/EditorPanelHelpers.h"

#include "../include/Parameters.h"
#include "../include/JuziLookAndFeel.h"

#include <cmath>

namespace juzi
{

SourceMixerPanel::SourceMixerPanel (juce::AudioProcessorValueTreeState& apvts)
{
    for (size_t o = 0; o < numOscs; ++o)
    {
        auto& osc = oscControls[o];
        const auto name = "OSC " + juce::String (o + 1);
        const auto shapeId = Parameters::oscShapeId (static_cast<int> (o));
        const auto levelId = Parameters::oscLevelId (static_cast<int> (o));
        const auto groupId = oscShapeRadioGroupBase + static_cast<int> (o);

        for (size_t i = 0; i < osc.shapeButtons.size (); ++i)
        {
            osc.shapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
            osc.shapeButtons[i].setRadioGroupId (groupId);
            osc.shapeButtons[i].onClick = [this, o, i]
            {
                oscControls[o].shapeButtons[i].setToggleState (true, juce::dontSendNotification);
                oscControls[o].shapeAttachment->setValueAsCompleteGesture (static_cast<float> (i));
            };
            addAndMakeVisible (osc.shapeButtons[i]);
        }

        osc.shapeLabel.setText (name, juce::dontSendNotification);
        osc.shapeLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        osc.shapeLabel.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (osc.shapeLabel);

        osc.shapeAttachment = std::make_unique<juce::ParameterAttachment> (
            *apvts.getParameter (shapeId),
            [this, o] (float newValue)
            {
                auto index = static_cast<int> (std::round (newValue));
                for (size_t i = 0; i < oscControls[o].shapeButtons.size (); ++i)
                    oscControls[o].shapeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                                   juce::dontSendNotification);
            },
            nullptr);
        osc.shapeAttachment->sendInitialUpdate ();

        osc.levelSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        osc.levelSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 35, 14);
        editor_detail::setDoubleClickDefault (osc.levelSlider, apvts, levelId);
        addAndMakeVisible (osc.levelSlider);
        osc.levelLabel.setText (name, juce::dontSendNotification);
        osc.levelLabel.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (osc.levelLabel);
        osc.levelAttachment = std::make_unique<SliderAttachment> (apvts, levelId, osc.levelSlider);
    }

    noiseLabel.setText ("MIXER", juce::dontSendNotification);
    noiseLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    noiseLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (noiseLabel);

    noiseLevelSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    noiseLevelSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 35, 14);
    editor_detail::setDoubleClickDefault (noiseLevelSlider, apvts, Parameters::noiseLevelId);
    addAndMakeVisible (noiseLevelSlider);
    noiseLevelLabel.setText ("Noise", juce::dontSendNotification);
    noiseLevelLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (noiseLevelLabel);
    noiseLevelAttachment = std::make_unique<SliderAttachment> (apvts, Parameters::noiseLevelId, noiseLevelSlider);

    outputVolumeKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    outputVolumeKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 14);
    editor_detail::setDoubleClickDefault (outputVolumeKnob, apvts, Parameters::outputVolumeId);
    addAndMakeVisible (outputVolumeKnob);
    outputVolumeLabel.setText ("Volume", juce::dontSendNotification);
    outputVolumeLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    outputVolumeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (outputVolumeLabel);
    outputVolumeAttachment = std::make_unique<SliderAttachment> (apvts, Parameters::outputVolumeId, outputVolumeKnob);
}

void SourceMixerPanel::paint (juce::Graphics& g)
{
    const auto inner = getLocalBounds ().reduced (2);
    constexpr auto oscAreaHeight = 18 + 2 + 4 * 20 + 4;

    g.setColour (JuziLookAndFeel::divider);
    g.drawVerticalLine (inner.getCentreX () - 2, static_cast<float> (inner.getY ()),
                        static_cast<float> (inner.getY () + oscAreaHeight));
    g.drawHorizontalLine (inner.getY () + oscAreaHeight + 40, static_cast<float> (inner.getX () + 2),
                          static_cast<float> (inner.getRight () - 2));

    if (outputVolumeDividerY > 0)
        g.drawHorizontalLine (outputVolumeDividerY, static_cast<float> (inner.getX () + 2),
                              static_cast<float> (inner.getRight () - 2));
}

void SourceMixerPanel::resized ()
{
    auto srcArea = getLocalBounds ().reduced (4);
    constexpr auto oscAreaHeight = 18 + 2 + 4 * 20;
    auto oscRow = srcArea.removeFromTop (oscAreaHeight);

    {
        auto osc1Column = oscRow.removeFromLeft (oscRow.getWidth () / 2);
        oscControls[0].shapeLabel.setBounds (osc1Column.removeFromTop (18));
        osc1Column.removeFromTop (2);
        for (auto& button : oscControls[0].shapeButtons)
            button.setBounds (osc1Column.removeFromTop (20));
    }

    {
        oscControls[1].shapeLabel.setBounds (oscRow.removeFromTop (18));
        oscRow.removeFromTop (2);
        for (auto& button : oscControls[1].shapeButtons)
            button.setBounds (oscRow.removeFromTop (20));
    }

    srcArea.removeFromTop (48);
    noiseLabel.setBounds (srcArea.removeFromTop (18));
    srcArea.removeFromTop (4);
    constexpr auto mixLabelWidth = 38;
    for (auto [label, slider] :
         {std::pair<juce::Label*, juce::Slider*>{&oscControls[0].levelLabel, &oscControls[0].levelSlider},
          {&oscControls[1].levelLabel, &oscControls[1].levelSlider}, {&noiseLevelLabel, &noiseLevelSlider}})
    {
        auto row = srcArea.removeFromTop (20);
        label->setBounds (row.removeFromLeft (mixLabelWidth));
        slider->setBounds (row);
        srcArea.removeFromTop (4);
    }

    srcArea.removeFromTop (8);
    outputVolumeDividerY = srcArea.getY ();
    srcArea.removeFromTop (10);
    outputVolumeLabel.setBounds (srcArea.removeFromTop (16));
    srcArea.removeFromTop (4);
    const auto knobSize = juce::jmin (90, srcArea.getHeight ());
    auto knobArea = srcArea.removeFromTop (knobSize);
    outputVolumeKnob.setBounds (knobArea.withSizeKeepingCentre (knobSize, knobSize));
}

} // namespace juzi
