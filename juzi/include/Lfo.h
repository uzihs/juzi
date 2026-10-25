#pragma once

#include <juce_core/juce_core.h>
#include "Oscillator.h"

namespace juzi
{

class Lfo
{
public:
    Lfo () = default;

    void reset () { osc.reset (); }
    void setSampleRate (double sampleRate) { osc.setSampleRate (sampleRate); }

    void setRate (float rateHz) { osc.setFrequency (static_cast<double> (rateHz)); }
    void setDepth (float newDepth) { depth = newDepth; }
    void setShape (WaveShape shape) { osc.setShape (shape); }

    /** Returns a unipolar (0..depth) sample and advances the phase. A depth boost in [0, 1]
        (the mod wheel) raises the depth towards full scale. */
    inline float getNextSample (float depthBoost = 0.0f)
    {
        auto raw = osc.getNextSample ();
        return (raw * 0.5f + 0.5f) * (depth + depthBoost * (1.0f - depth));
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Lfo)

private:
    Oscillator osc;
    float depth = 0.0f;
};

} // namespace juzi
