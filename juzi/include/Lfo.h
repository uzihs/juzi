#pragma once

#include <juce_core/juce_core.h>
#include "Oscillator.h"

namespace juzi
{

class Lfo
{
public:
    Lfo() = default;

    void reset()                           { osc.reset(); }
    void setSampleRate (double sampleRate)  { osc.setSampleRate (sampleRate); setRate (rate); }

    void setRate (float rateHz)            { rate = rateHz; osc.setFrequency (static_cast<double> (rate)); }
    void setDepth (float newDepth)          { depth = newDepth; }
    void setShape (WaveShape shape)        { osc.setShape (shape); }

    /** Returns a unipolar (0..depth) sample and advances the phase. */
    inline float getNextSample()
    {
        auto raw = osc.getNextSample();
        return (raw * 0.5f + 0.5f) * depth;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Lfo)

private:
    Oscillator osc;
    float rate = 0.0f;
    float depth = 0.0f;
};

} // namespace juzi
