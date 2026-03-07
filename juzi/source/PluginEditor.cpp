#include "../include/PluginEditor.h"
#include "../include/PluginProcessor.h"
#include <Version.h>

namespace juzi
{

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (p),
      processorRef (p),
      keyboardComponent (p.keyboardState,
                         juce::MidiKeyboardComponent::horizontalKeyboard)
{
    versionLabel.setText (juce::String ("juzi ") + versionString
                              + " (" + juce::String (buildNumber) + ")",
                          juce::dontSendNotification);
    versionLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    versionLabel.setFont (juce::FontOptions (14.0f));
    versionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (versionLabel);

    waveShapeComboBox.addItemList (waveShapeNames, 1);
    addAndMakeVisible (waveShapeComboBox);

    waveShapeLabel.setText ("Wave", juce::dontSendNotification);
    waveShapeLabel.setJustificationType (juce::Justification::centred);
    waveShapeLabel.attachToComponent (&waveShapeComboBox, false);
    addAndMakeVisible (waveShapeLabel);

    waveShapeAttachment = std::make_unique<ComboBoxAttachment> (p.apvts, Parameters::waveShapeId, waveShapeComboBox);

    filterTypeComboBox.addItemList (filterTypeNames, 1);
    addAndMakeVisible (filterTypeComboBox);

    filterTypeLabel.setText ("Filter", juce::dontSendNotification);
    filterTypeLabel.setJustificationType (juce::Justification::centred);
    filterTypeLabel.attachToComponent (&filterTypeComboBox, false);
    addAndMakeVisible (filterTypeLabel);

    filterTypeAttachment = std::make_unique<ComboBoxAttachment> (p.apvts, Parameters::filterTypeId, filterTypeComboBox);

    setupSlider (cutoffSlider, cutoffLabel, "Cutoff");
    cutoffSlider.setTextValueSuffix (" Hz");
    cutoffAttachment = std::make_unique<SliderAttachment> (p.apvts, Parameters::cutoffId, cutoffSlider);

    setupSlider (attackSlider,  attackLabel,  "Attack");
    setupSlider (decaySlider,   decayLabel,   "Decay");
    setupSlider (sustainSlider, sustainLabel, "Sustain");
    setupSlider (releaseSlider, releaseLabel, "Release");

    attackAttachment  = std::make_unique<SliderAttachment> (p.apvts, Parameters::attackId,  attackSlider);
    decayAttachment   = std::make_unique<SliderAttachment> (p.apvts, Parameters::decayId,   decaySlider);
    sustainAttachment = std::make_unique<SliderAttachment> (p.apvts, Parameters::sustainId, sustainSlider);
    releaseAttachment = std::make_unique<SliderAttachment> (p.apvts, Parameters::releaseId, releaseSlider);

    keyboardComponent.setAvailableRange (36, 96);
    addAndMakeVisible (keyboardComponent);
    setSize (600, 480);
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds();
    versionLabel.setBounds (area.removeFromTop (20));

    // Wave shape and filter type combo boxes side by side
    area.removeFromTop (20);
    auto comboArea = area.removeFromTop (40);
    auto comboWidth = 150;
    auto gap = 20;
    auto totalWidth = comboWidth * 2 + gap;
    auto startX = (comboArea.getWidth() - totalWidth) / 2;

    waveShapeComboBox.setBounds (startX, comboArea.getY() + 8, comboWidth, 24);
    filterTypeComboBox.setBounds (startX + comboWidth + gap, comboArea.getY() + 8, comboWidth, 24);

    // Filter cutoff knob
    area.removeFromTop (30);
    auto filterArea = area.removeFromTop (120);
    auto filterKnobWidth = 120;
    cutoffSlider.setBounds (filterArea.withSizeKeepingCentre (filterKnobWidth, filterArea.getHeight()));

    // ADSR knobs
    area.removeFromTop (30);
    auto adsrArea = area.removeFromTop (120);
    auto sliderWidth = adsrArea.getWidth() / 4;

    attackSlider.setBounds  (adsrArea.removeFromLeft (sliderWidth).reduced (10, 0));
    decaySlider.setBounds   (adsrArea.removeFromLeft (sliderWidth).reduced (10, 0));
    sustainSlider.setBounds (adsrArea.removeFromLeft (sliderWidth).reduced (10, 0));
    releaseSlider.setBounds (adsrArea.removeFromLeft (sliderWidth).reduced (10, 0));

    keyboardComponent.setBounds (area);
}

void PluginEditor::setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.attachToComponent (&slider, false);
    addAndMakeVisible (label);
}

} // namespace juzi
