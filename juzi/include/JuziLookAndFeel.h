#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace juzi
{

class JuziLookAndFeel : public juce::LookAndFeel_V4
{
public:
    // Colour palette
    static inline const juce::Colour bgDark{0xff1a1a2e};
    static inline const juce::Colour bgPanel{0xff16213e};
    static inline const juce::Colour bgInset{0xff121a33};
    static inline const juce::Colour accent{0xffff6f00};       // orange
    static inline const juce::Colour accentBright{0xffff9100}; // lighter orange
    static inline const juce::Colour highlight{0xff0288d1};    // blue
    static inline const juce::Colour highlightDim{0xff01579b}; // darker blue
    static inline const juce::Colour textColour{0xffe6e8f0};
    static inline const juce::Colour textDim{0xff9aa3c0};
    static inline const juce::Colour divider{0xff2a3459};
    static inline const juce::Colour controlOutline{0xff2f3a62};
    static inline const juce::Colour gridLine{0xff202a4a};
    static inline const juce::Colour knobTrack{0xff2b3556};
    static inline const juce::Colour knobBody{0xff222c4a};
    static inline const juce::Colour knobOutline{0xff34406a};
    static inline const juce::Colour keyWhite{0xffeef0f6};
    static inline const juce::Colour keyBlack{0xff1b1f2e};
    static inline const juce::Colour keySeparator{0xff888888};

    // One colour per kind of section, reused for its modulation sources.
    static inline const juce::Colour oscColour{0xffff8a1f};
    static inline const juce::Colour filterColour{0xffc792ff};
    static inline const juce::Colour envColour{0xff3ddc97};
    static inline const juce::Colour lfoColour{0xff4fb3ff};
    static inline const juce::Colour wheelColour{0xffffd166};

    // Slider property: draw the value arc/bar from the centre instead of the minimum.
    static inline const juce::Identifier bipolarProperty{"bipolar"};
    // Slider property: draw a vertical slider as a performance wheel.
    static inline const juce::Identifier wheelProperty{"wheel"};

    JuziLookAndFeel ()
    {
        setColour (juce::ResizableWindow::backgroundColourId, bgDark);
        setColour (juce::Label::textColourId, textColour);

        setColour (juce::Slider::rotarySliderFillColourId, oscColour);
        setColour (juce::Slider::rotarySliderOutlineColourId, knobTrack);
        setColour (juce::Slider::trackColourId, oscColour);
        setColour (juce::Slider::backgroundColourId, bgInset);
        setColour (juce::Slider::thumbColourId, accentBright);
        setColour (juce::Slider::textBoxTextColourId, textColour);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

        setColour (juce::TextButton::buttonColourId, bgPanel);
        setColour (juce::TextButton::buttonOnColourId, oscColour);
        setColour (juce::TextButton::textColourOffId, textColour);
        setColour (juce::TextButton::textColourOnId, bgDark);

        setColour (juce::ComboBox::backgroundColourId, bgInset);
        setColour (juce::ComboBox::outlineColourId, controlOutline);
        setColour (juce::ComboBox::textColourId, textColour);
        setColour (juce::ComboBox::arrowColourId, textDim);
        setColour (juce::PopupMenu::backgroundColourId, bgPanel);
        setColour (juce::PopupMenu::textColourId, textColour);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, oscColour.withAlpha (0.3f));
        setColour (juce::PopupMenu::highlightedTextColourId, textColour);

        setColour (juce::TooltipWindow::backgroundColourId, bgInset);
        setColour (juce::TooltipWindow::textColourId, textColour);
        setColour (juce::TooltipWindow::outlineColourId, controlOutline);

        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, keyWhite);
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, keyBlack);
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, keySeparator);
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, highlight.withAlpha (0.3f));
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent.withAlpha (0.6f));
        setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour{0xff5b6280});
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat ();
        auto radius = juce::jmin (bounds.getWidth (), bounds.getHeight ()) / 2.0f - 2.0f;
        auto centre = bounds.getCentre ();
        auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        auto arcRadius = radius - 2.0f;
        const juce::PathStrokeType arcStroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderOutlineColourId));
        g.strokePath (track, arcStroke);

        const auto fromAngle = isBipolar (slider) ? (rotaryStartAngle + rotaryEndAngle) * 0.5f : rotaryStartAngle;
        if (std::abs (angle - fromAngle) > 0.01f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (fromAngle, angle),
                                 juce::jmax (fromAngle, angle), true);
            g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
            g.strokePath (value, arcStroke);
        }

        auto knobRadius = radius * 0.62f;
        auto knob = juce::Rectangle<float> (knobRadius * 2.0f, knobRadius * 2.0f).withCentre (centre);
        g.setColour (knobBody);
        g.fillEllipse (knob);
        g.setColour (knobOutline);
        g.drawEllipse (knob, 1.0f);

        juce::Path pointer;
        pointer.startNewSubPath (0.0f, 0.0f);
        pointer.lineTo (0.0f, -knobRadius * 0.8f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre));
        g.setColour (textColour);
        g.strokePath (pointer,
                      juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                           float maxSliderPos, juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearVertical && isWheel (slider))
        {
            drawWheel (g, juce::Rectangle<int> (x, y, width, height).toFloat (), sliderPos, slider);
            return;
        }

        if (!isBipolar (slider) || style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style,
                                              slider);
            return;
        }

        auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat ();
        auto bar = bounds.withSizeKeepingCentre (bounds.getWidth (), 8.0f);
        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.fillRoundedRectangle (bar, 4.0f);

        const auto centreX = bounds.getCentreX ();
        auto fill = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (centreX, sliderPos), bar.getY (),
                                                                juce::jmax (centreX, sliderPos), bar.getBottom ());
        g.setColour (slider.findColour (juce::Slider::trackColourId));
        g.fillRoundedRectangle (fill, 4.0f);

        g.setColour (juce::Colour{0xff4a5684});
        g.fillRect (juce::Rectangle<float> (1.0f, bar.getHeight () + 6.0f).withCentre ({centreX, bar.getCentreY ()}));
    }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* label = LookAndFeel_V4::createSliderTextBox (slider);
        label->setFont (juce::FontOptions (12.0f));
        return label;
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds ().toFloat ().reduced (0.5f);
        auto fill = backgroundColour;
        if (shouldDrawButtonAsDown)
            fill = fill.brighter (0.2f);
        else if (shouldDrawButtonAsHighlighted)
            fill = fill.brighter (0.1f);

        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 6.0f);
        if (!button.getToggleState ())
        {
            g.setColour (controlOutline);
            g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
        }
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::FontOptions (juce::jmin (13.0f, static_cast<float> (buttonHeight) * 0.6f), juce::Font::bold);
    }

    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        if (label.isBeingEdited ())
            return;

        g.setColour (label.findColour (juce::Label::textColourId));
        g.setFont (label.getFont ());
        g.drawText (label.getText (), label.getLocalBounds (), label.getJustificationType (), true);
    }

private:
    static bool isBipolar (const juce::Slider& slider)
    {
        return static_cast<bool> (slider.getProperties ().getWithDefault (bipolarProperty, false));
    }

    static bool isWheel (const juce::Slider& slider)
    {
        return static_cast<bool> (slider.getProperties ().getWithDefault (wheelProperty, false));
    }

    // A recessed wheel: the fill runs from the rest position (centre or bottom) to the grip line.
    static void drawWheel (juce::Graphics& g, juce::Rectangle<float> bounds, float sliderPos, juce::Slider& slider)
    {
        const auto body = bounds.reduced (2.0f, 0.0f);
        g.setColour (bgInset);
        g.fillRoundedRectangle (body, 5.0f);
        g.setColour (controlOutline);
        g.drawRoundedRectangle (body, 5.0f, 1.0f);

        const auto restY = isBipolar (slider) ? body.getCentreY () : body.getBottom ();
        const auto fill = juce::Rectangle<float>::leftTopRightBottom (
            body.getX () + 3.0f, juce::jmin (restY, sliderPos), body.getRight () - 3.0f, juce::jmax (restY, sliderPos));
        g.setColour (slider.findColour (juce::Slider::trackColourId).withAlpha (0.35f));
        g.fillRoundedRectangle (fill, 3.0f);

        g.setColour (slider.findColour (juce::Slider::trackColourId));
        g.fillRoundedRectangle (
            juce::Rectangle<float> (body.getWidth () - 4.0f, 4.0f).withCentre ({body.getCentreX (), sliderPos}), 2.0f);
    }
};

} // namespace juzi
