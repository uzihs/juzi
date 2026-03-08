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
    setLookAndFeel (&lookAndFeel);

    versionLabel.setText (juce::String ("juzi ") + versionString
                              + " (" + juce::String (buildNumber) + ")",
                          juce::dontSendNotification);
    versionLabel.setFont (juce::FontOptions (14.0f));
    versionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (versionLabel);

    // Wave shape radio buttons
    for (size_t i = 0; i < waveShapeButtons.size(); ++i)
    {
        waveShapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
        waveShapeButtons[i].setRadioGroupId (waveShapeRadioGroupId);
        waveShapeButtons[i].onClick = [this, i] {
            waveShapeButtons[i].setToggleState (true, juce::dontSendNotification);
            waveShapeParamAttachment->setValueAsCompleteGesture (static_cast<float> (i));
        };
        addAndMakeVisible (waveShapeButtons[i]);
    }

    waveShapeLabel.setText ("WAVE SHAPE", juce::dontSendNotification);
    waveShapeLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    waveShapeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (waveShapeLabel);

    waveShapeParamAttachment = std::make_unique<juce::ParameterAttachment> (
        *p.apvts.getParameter (Parameters::waveShapeId),
        [this] (float newValue) {
            auto index = static_cast<int> (std::round (newValue));
            for (size_t i = 0; i < waveShapeButtons.size(); ++i)
                waveShapeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                    juce::dontSendNotification);
        },
        nullptr);
    waveShapeParamAttachment->sendInitialUpdate();

    // Filter type radio buttons
    for (size_t i = 0; i < filterTypeButtons.size(); ++i)
    {
        filterTypeButtons[i].setButtonText (filterTypeNames[static_cast<int> (i)]);
        filterTypeButtons[i].setRadioGroupId (filterTypeRadioGroupId);
        filterTypeButtons[i].onClick = [this, i] {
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
        *p.apvts.getParameter (Parameters::filterTypeId),
        [this] (float newValue) {
            auto index = static_cast<int> (std::round (newValue));
            for (size_t i = 0; i < filterTypeButtons.size(); ++i)
                filterTypeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                     juce::dontSendNotification);
        },
        nullptr);
    filterTypeParamAttachment->sendInitialUpdate();

    // Cutoff knob
    cutoffSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    cutoffSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    cutoffSlider.setTextValueSuffix (" Hz");
    addAndMakeVisible (cutoffSlider);

    cutoffLabel.setText ("Cutoff Frequency", juce::dontSendNotification);
    cutoffLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (cutoffLabel);

    cutoffAttachment = std::make_unique<SliderAttachment> (p.apvts, Parameters::cutoffId, cutoffSlider);

    // ADSR sliders
    adsrLabel.setText ("ADSR ENVELOPE", juce::dontSendNotification);
    adsrLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    adsrLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (adsrLabel);

    setupSlider (attackSlider,  attackLabel,  "Attack");
    setupSlider (decaySlider,   decayLabel,   "Decay");
    setupSlider (sustainSlider, sustainLabel, "Sustain");
    setupSlider (releaseSlider, releaseLabel, "Release");

    attackAttachment  = std::make_unique<SliderAttachment> (p.apvts, Parameters::attackId,  attackSlider);
    decayAttachment   = std::make_unique<SliderAttachment> (p.apvts, Parameters::decayId,   decaySlider);
    sustainAttachment = std::make_unique<SliderAttachment> (p.apvts, Parameters::sustainId, sustainSlider);
    releaseAttachment = std::make_unique<SliderAttachment> (p.apvts, Parameters::releaseId, releaseSlider);

    keyboardComponent.setAvailableRange (21, 108);
    addAndMakeVisible (keyboardComponent);
    setSize (750, 420);
}

PluginEditor::~PluginEditor()
{
    setLookAndFeel (nullptr);
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (JuziLookAndFeel::bgDark);

    // Draw border around the synth panel area
    auto bounds = getLocalBounds().reduced (4);
    bounds.removeFromTop (18);
    bounds.removeFromBottom (82);
    g.setColour (JuziLookAndFeel::divider);
    g.drawRoundedRectangle (bounds.toFloat(), 6.0f, 1.5f);

    // Draw vertical separator lines between the 3 columns
    auto inner = bounds.reduced (2);
    auto colWidth = inner.getWidth() / 4;
    auto col1X = inner.getX() + colWidth;
    auto col2X = col1X + colWidth;
    g.setColour (JuziLookAndFeel::divider);
    g.drawVerticalLine (col1X, static_cast<float> (inner.getY()), static_cast<float> (inner.getBottom()));
    g.drawVerticalLine (col2X, static_cast<float> (inner.getY()), static_cast<float> (inner.getBottom()));

    // Section header underlines
    auto headerY = static_cast<float> (inner.getY() + 28);
    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (inner.getX() + 4), static_cast<float> (col1X - 4));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (col1X + 4), static_cast<float> (col2X - 4));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (col2X + 4), static_cast<float> (inner.getRight() - 4));
}

void PluginEditor::resized()
{
    auto area = getLocalBounds();
    versionLabel.setBounds (area.removeFromTop (20));

    // Keyboard at bottom
    auto keyboardArea = area.removeFromBottom (80);
    keyboardComponent.setBounds (keyboardArea);

    // The remaining area is the synth panel, divided into 3 columns:
    // Wave Shape (1/4) | Filter (1/4) | ADSR Envelope (2/4)
    auto panel = area.reduced (6, 2);
    auto colWidth = panel.getWidth() / 4;

    // --- Column 1: Wave Shape ---
    auto waveCol = panel.removeFromLeft (colWidth).reduced (4);
    waveShapeLabel.setBounds (waveCol.removeFromTop (28));
    waveCol.removeFromTop (4);
    for (auto& button : waveShapeButtons)
        button.setBounds (waveCol.removeFromTop (24));

    // --- Column 2: Filter ---
    auto filterCol = panel.removeFromLeft (colWidth).reduced (4);
    filterTypeLabel.setBounds (filterCol.removeFromTop (28));
    filterCol.removeFromTop (4);
    for (auto& button : filterTypeButtons)
        button.setBounds (filterCol.removeFromTop (24));

    filterCol.removeFromTop (8);
    cutoffLabel.setBounds (filterCol.removeFromTop (20));
    cutoffSlider.setBounds (filterCol.reduced (4));

    // --- Column 3: ADSR Envelope (takes remaining 2/4 width) ---
    auto adsrCol = panel.reduced (4);
    adsrLabel.setBounds (adsrCol.removeFromTop (28));

    adsrCol.removeFromBottom (60);  // trim bottom so value text boxes sit tighter
    adsrCol.removeFromTop (80);     // push labels down closer to knobs
    auto labelRow = adsrCol.removeFromTop (18);
    auto knobArea = adsrCol;
    auto knobWidth = knobArea.getWidth() / 4;

    auto attackArea  = knobArea.removeFromLeft (knobWidth).reduced (4, 0);
    auto decayArea   = knobArea.removeFromLeft (knobWidth).reduced (4, 0);
    auto sustainArea = knobArea.removeFromLeft (knobWidth).reduced (4, 0);
    auto releaseArea = knobArea.removeFromLeft (knobWidth).reduced (4, 0);

    auto labelWidth = labelRow.getWidth() / 4;
    attackLabel.setBounds  (labelRow.removeFromLeft (labelWidth));
    decayLabel.setBounds   (labelRow.removeFromLeft (labelWidth));
    sustainLabel.setBounds (labelRow.removeFromLeft (labelWidth));
    releaseLabel.setBounds (labelRow.removeFromLeft (labelWidth));

    attackSlider.setBounds  (attackArea);
    decaySlider.setBounds   (decayArea);
    sustainSlider.setBounds (sustainArea);
    releaseSlider.setBounds (releaseArea);
}

void PluginEditor::setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

} // namespace juzi
