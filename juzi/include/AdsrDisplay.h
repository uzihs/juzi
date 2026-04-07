#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "JuziLookAndFeel.h"

namespace juzi
{

class AdsrDisplay : public juce::Component
{
public:
    AdsrDisplay() = default;

    void setParameters (float attack, float decay, float sustain, float release)
    {
        attackSec = attack;
        decaySec = decay;
        sustainLevel = juce::jlimit (0.0f, 1.0f, sustain);
        releaseSec = release;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (2.0f);

        g.setColour (JuziLookAndFeel::bgPanel);
        g.fillRoundedRectangle (bounds, 3.0f);
        g.setColour (JuziLookAndFeel::divider);
        g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

        const float w = bounds.getWidth();
        const float h = bounds.getHeight();
        const float pad = 4.0f;
        const float drawW = w - pad * 2.0f;
        const float drawH = h - pad * 2.0f;
        const float left  = bounds.getX() + pad;
        const float top   = bounds.getY() + pad;
        const float bot   = top + drawH;

        // Sustain gets a fixed 25 % of the width; A+D+R share the remaining 75 %
        const float sustainFrac = 0.25f;
        const float timeFrac    = 1.0f - sustainFrac;
        const float total       = attackSec + decaySec + releaseSec;
        const float safeTotal   = total > 0.0f ? total : 1.0f;

        const float xA = left + (attackSec / safeTotal) * timeFrac * drawW;  // A portion
        const float xD = xA  + (decaySec / safeTotal) * timeFrac * drawW;  // D end
        const float xS = xD  + sustainFrac * drawW;                  // S end
        const float xR = xS  + (releaseSec / safeTotal) * timeFrac * drawW;  // R end

        // Clamp all x positions to the drawable area
        auto cx = [&] (float x) { return juce::jlimit (left, left + drawW, x); };

        const float sustainY = top + (1.0f - sustainLevel) * drawH;

        juce::Path path;
        path.startNewSubPath (left,    bot);          // start at silence
        path.lineTo (cx (xA), top);                   // attack peak
        path.lineTo (cx (xD), sustainY);              // decay to sustain level
        path.lineTo (cx (xS), sustainY);              // sustain hold
        path.lineTo (cx (xR), bot);                   // release to silence

        g.setColour (JuziLookAndFeel::highlight);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered,
                                                   juce::PathStrokeType::rounded));

        // Faint fill under the envelope
        juce::Path fill = path;
        fill.lineTo (left, bot);
        fill.closeSubPath();
        g.setColour (JuziLookAndFeel::highlight.withAlpha (0.12f));
        g.fillPath (fill);
    }

private:
    // Default values for a reasonable-looking envelope, to avoid a flat line when the plugin is first loaded.
    float attackSec = 0.1f;
    float decaySec = 0.1f;
    float sustainLevel = 0.8f;
    float releaseSec = 0.3f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdsrDisplay)
};

} // namespace juzi
