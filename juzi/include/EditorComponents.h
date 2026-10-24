#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "JuziLookAndFeel.h"
#include "Oscillator.h"
#include <cmath>
#include <functional>
#include <optional>

namespace juzi
{

// A card with a coloured dot and a title. The owner lays out the card's children through onLayout,
// which receives the header space to the right of the title and the content area below it.
class SectionPanel final : public juce::Component
{
public:
    static constexpr int padding = 10;
    static constexpr int headerHeight = 18;
    static constexpr int headerGap = 8;

    SectionPanel ()
    {
        titleLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        titleLabel.setJustificationType (juce::Justification::centredLeft);
        titleLabel.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (titleLabel);
    }

    void setTitle (const juce::String& title, juce::Colour newAccent)
    {
        setName (title);
        titleLabel.setText (title, juce::dontSendNotification);
        accent = newAccent;
        repaint ();
    }

    juce::Label& getTitleLabel () { return titleLabel; }

    // Width of the title label; header controls may use the space after it.
    void setTitleWidth (int width) { titleWidth = width; }

    std::function<void (juce::Rectangle<int> headerSpace, juce::Rectangle<int> content)> onLayout;

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds ().toFloat ().reduced (0.5f);
        g.setColour (JuziLookAndFeel::bgPanel);
        g.fillRoundedRectangle (bounds, 10.0f);
        g.setColour (JuziLookAndFeel::divider);
        g.drawRoundedRectangle (bounds, 10.0f, 1.0f);

        if (!accent.isTransparent ())
        {
            g.setColour (accent);
            g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f)
                               .withCentre ({static_cast<float> (padding) + 4.0f,
                                             static_cast<float> (padding + headerHeight / 2)}));
        }
    }

    void resized () override
    {
        auto area = getLocalBounds ().reduced (padding);
        auto header = area.removeFromTop (headerHeight);
        area.removeFromTop (headerGap);

        header.removeFromLeft (14);
        titleLabel.setBounds (header.removeFromLeft (juce::jmin (titleWidth, header.getWidth ())));

        if (onLayout)
            onLayout (header, area);
    }

private:
    juce::Label titleLabel;
    juce::Colour accent;
    int titleWidth = 1 << 16;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SectionPanel)
};

// One segment of a segmented choice control, showing either text or a waveform icon. Rounds only the
// outer corners of the group (set with setConnectedEdges) and fills with the accent colour when selected.
class SegmentButton final : public juce::Button
{
public:
    SegmentButton () : juce::Button ({}) {}

    void setAccent (juce::Colour newAccent) { accent = newAccent; }
    void setIcon (WaveShape shape) { icon = shape; }

    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = getLocalBounds ().toFloat ().reduced (0.5f);
        const auto radius = 6.0f;
        const auto roundLeft = !isConnectedOnLeft ();
        const auto roundRight = !isConnectedOnRight ();

        juce::Path outline;
        outline.addRoundedRectangle (bounds.getX (), bounds.getY (), bounds.getWidth (), bounds.getHeight (), radius,
                                     radius, roundLeft, roundRight, roundLeft, roundRight);

        auto fill = getToggleState () ? accent : JuziLookAndFeel::bgInset;
        if (shouldDrawButtonAsDown)
            fill = fill.brighter (0.2f);
        else if (shouldDrawButtonAsHighlighted)
            fill = fill.brighter (0.12f);

        g.setColour (fill);
        g.fillPath (outline);
        g.setColour (JuziLookAndFeel::controlOutline);
        g.strokePath (outline, juce::PathStrokeType (1.0f));

        const auto foreground = getToggleState () ? JuziLookAndFeel::bgDark : juce::Colour{0xffc3c8dc};
        g.setColour (foreground);

        if (icon.has_value ())
        {
            auto iconArea = bounds.withSizeKeepingCentre (20.0f, 12.0f);
            juce::Path path;
            constexpr int points = 48;
            for (int i = 0; i <= points; ++i)
            {
                const auto proportion = static_cast<double> (i) / points;
                const auto sample =
                    Oscillator::computeWaveform (proportion * juce::MathConstants<double>::twoPi, *icon);
                const auto x = iconArea.getX () + static_cast<float> (proportion) * iconArea.getWidth ();
                const auto y = iconArea.getCentreY () - sample * iconArea.getHeight () * 0.5f;
                if (i == 0)
                    path.startNewSubPath (x, y);
                else
                    path.lineTo (x, y);
            }
            g.strokePath (path,
                          juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (getButtonText (), getLocalBounds (), juce::Justification::centred, true);
        }
    }

private:
    juce::Colour accent = JuziLookAndFeel::oscColour;
    std::optional<WaveShape> icon;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SegmentButton)
};

// A static picture of a waveform, using the same waveform function as the oscillators. Optionally marks
// a position within the cycle, e.g. an LFO's current phase.
class WaveShapePreview final : public juce::Component
{
public:
    explicit WaveShapePreview (double cyclesToShow = 2.0) : cycles (cyclesToShow) {}

    void setShape (WaveShape newShape)
    {
        shape = newShape;
        repaint ();
    }

    void setColour (juce::Colour newColour)
    {
        colour = newColour;
        repaint ();
    }

    void setDimmed (bool shouldBeDimmed)
    {
        if (dimmed != shouldBeDimmed)
        {
            dimmed = shouldBeDimmed;
            repaint ();
        }
    }

    // A phase in [0, 1) shows the marker; std::nullopt hides it.
    void setPhase (std::optional<float> newPhase)
    {
        if (phase != newPhase)
        {
            phase = newPhase;
            repaint ();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds ().toFloat ();
        g.setColour (JuziLookAndFeel::bgInset);
        g.fillRoundedRectangle (bounds, 6.0f);

        auto plot = bounds.reduced (6.0f, 4.0f);
        g.setColour (JuziLookAndFeel::divider);
        g.drawHorizontalLine (juce::roundToInt (plot.getCentreY ()), plot.getX (), plot.getRight ());

        const auto traceColour = dimmed ? JuziLookAndFeel::textDim.withAlpha (0.5f) : colour;
        const auto yFor = [&plot, this] (double proportion)
        {
            const auto sample =
                Oscillator::computeWaveform (proportion * cycles * juce::MathConstants<double>::twoPi, shape);
            return plot.getCentreY () - sample * plot.getHeight () * 0.5f;
        };

        juce::Path path;
        const auto points = juce::jmax (2, juce::roundToInt (plot.getWidth ()));
        for (int i = 0; i <= points; ++i)
        {
            const auto proportion = static_cast<double> (i) / points;
            const auto x = plot.getX () + static_cast<float> (proportion) * plot.getWidth ();
            if (i == 0)
                path.startNewSubPath (x, yFor (proportion));
            else
                path.lineTo (x, yFor (proportion));
        }
        g.setColour (traceColour);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (phase.has_value ())
        {
            const auto proportion = static_cast<double> (*phase) / cycles;
            const auto x = plot.getX () + static_cast<float> (proportion) * plot.getWidth ();
            g.setColour (traceColour.withAlpha (0.4f));
            g.drawVerticalLine (juce::roundToInt (x), bounds.getY (), bounds.getBottom ());
            g.setColour (traceColour);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({x, yFor (proportion)}));
        }
    }

private:
    double cycles;
    WaveShape shape = WaveShape::Sine;
    juce::Colour colour = JuziLookAndFeel::oscColour;
    bool dimmed = false;
    std::optional<float> phase;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveShapePreview)
};

// Magnitude response of the voice filter (a TPT state-variable filter at its default resonance) on a
// logarithmic 20 Hz – 20 kHz axis.
class FilterResponseDisplay final : public juce::Component
{
public:
    static constexpr float minFrequency = 20.0f;
    static constexpr float maxFrequency = 20000.0f;
    static constexpr float topDb = 6.0f;
    static constexpr float bottomDb = -30.0f;

    FilterResponseDisplay () = default;

    // A sample rate of 0 (not yet known) draws the analogue prototype.
    void setFilter (FilterType newType, float newCutoff, double newSampleRate)
    {
        type = newType;
        cutoff = juce::jlimit (minFrequency, maxFrequency, newCutoff);
        sampleRate = newSampleRate;
        repaint ();
    }

    double getSampleRate () const { return sampleRate; }

    static float magnitudeAt (FilterType filterType, float frequency, float cutoffFrequency, double rate)
    {
        // The TPT filter is the analogue prototype under a prewarped bilinear transform, so its
        // response at f is the prototype's at tan(pi f / rate) / tan(pi fc / rate).
        auto x = static_cast<double> (frequency) / cutoffFrequency;
        if (rate > 0.0)
        {
            const auto nearNyquist = 0.4999 * rate;
            const auto warp = [rate, nearNyquist] (double f)
            { return std::tan (juce::MathConstants<double>::pi * juce::jmin (f, nearNyquist) / rate); };
            x = warp (frequency) / warp (cutoffFrequency);
        }

        // At the default resonance (Q = 1/sqrt 2), (1 - x^2)^2 + (x/Q)^2 = 1 + x^4.
        const auto denominator = static_cast<float> (std::sqrt (1.0 + x * x * x * x));
        const auto ratio = static_cast<float> (x);
        switch (filterType)
        {
        case FilterType::LowPass:
            return 1.0f / denominator;
        case FilterType::HighPass:
            return ratio * ratio / denominator;
        case FilterType::BandPass:
            return ratio / denominator;
        case FilterType::Off:
        default:
            return 1.0f;
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds ().toFloat ();
        g.setColour (JuziLookAndFeel::bgInset);
        g.fillRoundedRectangle (bounds, 6.0f);

        auto plot = bounds.reduced (2.0f, 6.0f);
        const auto xFor = [&plot] (float frequency)
        {
            return plot.getX () +
                   std::log (frequency / minFrequency) / std::log (maxFrequency / minFrequency) * plot.getWidth ();
        };
        const auto yFor = [&plot] (float db) {
            return plot.getY () + (topDb - juce::jlimit (bottomDb, topDb, db)) / (topDb - bottomDb) * plot.getHeight ();
        };

        g.setColour (JuziLookAndFeel::divider);
        g.drawHorizontalLine (juce::roundToInt (yFor (0.0f)), plot.getX (), plot.getRight ());

        const auto cutoffX = xFor (cutoff);
        if (type != FilterType::Off)
        {
            g.setColour (JuziLookAndFeel::filterColour.withAlpha (0.35f));
            const float dashes[] = {3.0f, 3.0f};
            g.drawDashedLine ({cutoffX, bounds.getY (), cutoffX, bounds.getBottom ()}, dashes, 2);
        }

        juce::Path curve;
        const auto points = juce::jmax (2, juce::roundToInt (plot.getWidth ()));
        for (int i = 0; i <= points; ++i)
        {
            const auto proportion = static_cast<float> (i) / static_cast<float> (points);
            const auto frequency = minFrequency * std::pow (maxFrequency / minFrequency, proportion);
            const auto db =
                juce::Decibels::gainToDecibels (magnitudeAt (type, frequency, cutoff, sampleRate), bottomDb - 1.0f);
            const auto x = plot.getX () + proportion * plot.getWidth ();
            if (i == 0)
                curve.startNewSubPath (x, yFor (db));
            else
                curve.lineTo (x, yFor (db));
        }

        auto fill = curve;
        fill.lineTo (plot.getRight (), bounds.getBottom ());
        fill.lineTo (plot.getX (), bounds.getBottom ());
        fill.closeSubPath ();
        g.setColour (JuziLookAndFeel::filterColour.withAlpha (0.14f));
        g.fillPath (fill);
        g.setColour (JuziLookAndFeel::filterColour);
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        g.setColour (JuziLookAndFeel::textDim);
        g.setFont (juce::FontOptions (9.0f));
        g.drawText ("20", bounds.reduced (5.0f, 2.0f), juce::Justification::bottomLeft);
        g.drawText ("20k", bounds.reduced (5.0f, 2.0f), juce::Justification::bottomRight);
    }

private:
    FilterType type = FilterType::Off;
    float cutoff = 2000.0f;
    double sampleRate = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterResponseDisplay)
};

} // namespace juzi
