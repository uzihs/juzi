#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Oscillator.h"
#include "JuziLookAndFeel.h"

namespace juzi
{

class WaveformDisplay : public juce::Component
{
public:
    WaveformDisplay() = default;

    void setWaveShape (WaveShape shape)
    {
        currentShape = shape;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (2.0f);

        g.setColour (JuziLookAndFeel::bgPanel);
        g.fillRoundedRectangle (bounds, 3.0f);

        g.setColour (JuziLookAndFeel::divider);
        g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

        const auto numPoints = static_cast<int> (bounds.getWidth());
        if (numPoints < 2)
            return;

        juce::Path path;
        for (int i = 0; i < numPoints; ++i)
        {
            auto angle  = static_cast<double> (i) / static_cast<double> (numPoints - 1)
                          * juce::MathConstants<double>::twoPi;
            auto sample = Oscillator::computeWaveform (angle, currentShape);
            auto x      = bounds.getX() + static_cast<float> (i);
            auto y      = bounds.getCentreY() - sample * bounds.getHeight() * 0.4f;

            if (i == 0) path.startNewSubPath (x, y);
            else        path.lineTo (x, y);
        }

        g.setColour (JuziLookAndFeel::accentBright);
        g.strokePath (path, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

private:
    WaveShape currentShape = WaveShape::Sine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformDisplay)
};

} // namespace juzi
