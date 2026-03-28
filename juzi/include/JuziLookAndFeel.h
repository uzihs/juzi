#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace juzi
{

class JuziLookAndFeel : public juce::LookAndFeel_V4
{
public:
    // Colour palette
    static inline const juce::Colour bgDark       { 0xff1a1a2e };
    static inline const juce::Colour bgPanel      { 0xff16213e };
    static inline const juce::Colour accent       { 0xffff6f00 };  // orange
    static inline const juce::Colour accentBright  { 0xffff9100 };  // lighter orange
    static inline const juce::Colour highlight     { 0xff0288d1 };  // blue
    static inline const juce::Colour highlightDim  { 0xff01579b };  // darker blue
    static inline const juce::Colour textColour    { 0xffe0e0e0 };
    static inline const juce::Colour textDim       { 0xff9e9e9e };
    static inline const juce::Colour divider       { 0xff3a3a5c };
    static inline const juce::Colour keyWhite      { 0xfff5f5f5 };
    static inline const juce::Colour keyBlack      { 0xff2a2a2a };
    static inline const juce::Colour keySeparator  { 0xff888888 };

    JuziLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, bgDark);
        setColour (juce::Label::textColourId, textColour);

        // Slider colours
        setColour (juce::Slider::rotarySliderFillColourId, accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, highlightDim);
        setColour (juce::Slider::thumbColourId, accentBright);
        setColour (juce::Slider::textBoxTextColourId, textColour);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, bgPanel);

        // Toggle button colours
        setColour (juce::ToggleButton::textColourId, textColour);
        setColour (juce::ToggleButton::tickColourId, accent);
        setColour (juce::ToggleButton::tickDisabledColourId, textDim);

        // Keyboard colours
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, keyWhite);
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, keyBlack);
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, keySeparator);
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, highlight.withAlpha (0.3f));
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent.withAlpha (0.6f));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& /*slider*/) override
    {
        auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
        auto centreX = bounds.getCentreX();
        auto centreY = bounds.getCentreY();
        auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Background arc
        juce::Path bgArc;
        bgArc.addCentredArc (centreX, centreY, radius - 4.0f, radius - 4.0f,
                             0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (highlightDim);
        g.strokePath (bgArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));

        // Value arc
        juce::Path valueArc;
        valueArc.addCentredArc (centreX, centreY, radius - 4.0f, radius - 4.0f,
                                0.0f, rotaryStartAngle, angle, true);
        g.setColour (accent);
        g.strokePath (valueArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));

        // Knob body
        auto knobRadius = radius * 0.6f;
        g.setColour (bgPanel.brighter (0.15f));
        g.fillEllipse (centreX - knobRadius, centreY - knobRadius,
                        knobRadius * 2.0f, knobRadius * 2.0f);

        g.setColour (highlight);
        g.drawEllipse (centreX - knobRadius, centreY - knobRadius,
                        knobRadius * 2.0f, knobRadius * 2.0f, 1.5f);

        // Pointer line
        juce::Path pointer;
        auto pointerLength = knobRadius * 0.8f;
        auto pointerThickness = 2.5f;
        pointer.addRoundedRectangle (-pointerThickness * 0.5f, -knobRadius + 2.0f,
                                      pointerThickness, pointerLength, 1.0f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centreX, centreY));
        g.setColour (accentBright);
        g.fillPath (pointer);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted,
                           bool /*shouldDrawButtonAsDown*/) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        auto tickSize = 14.0f;
        auto tickBounds = bounds.removeFromLeft (tickSize + 6.0f)
                              .withSizeKeepingCentre (tickSize, tickSize);

        // Radio circle background
        g.setColour (button.getToggleState() ? accent : highlightDim);
        g.drawEllipse (tickBounds, 1.5f);

        // Filled dot when selected
        if (button.getToggleState())
        {
            g.setColour (accent);
            g.fillEllipse (tickBounds.reduced (3.5f));
        }

        // Hover highlight
        if (shouldDrawButtonAsHighlighted)
        {
            g.setColour (highlight.withAlpha (0.15f));
            g.fillRoundedRectangle (button.getLocalBounds().toFloat(), 3.0f);
        }

        // Text
        g.setColour (button.getToggleState() ? textColour : textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (button.getButtonText(), bounds.toNearestInt(),
                    juce::Justification::centredLeft);
    }

    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        g.setColour (label.findColour (juce::Label::textColourId));
        g.setFont (label.getFont());
        g.drawText (label.getText(), label.getLocalBounds(),
                    label.getJustificationType(), true);
    }
};

} // namespace juzi
