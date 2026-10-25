#pragma once

#include <juce_core/juce_core.h>
#include "juzi_consts.h"
#include <cmath>

namespace juzi
{

class Oscillator
{
public:
    Oscillator () = default;

    void reset () { phase = 0.0; }
    void setSampleRate (double newSampleRate) { sampleRate = newSampleRate; }
    void setFrequency (double frequencyHz)
    {
        angleDelta = frequencyHz * juce::MathConstants<double>::twoPi / sampleRate;
    }
    void setShape (WaveShape newShape) { shape = newShape; }

    /** Position within the current cycle, in [0, 1). */
    double getNormalisedPhase () const
    {
        const auto wrapped = std::fmod (phase, juce::MathConstants<double>::twoPi);
        return (wrapped < 0.0 ? wrapped + juce::MathConstants<double>::twoPi : wrapped) /
               juce::MathConstants<double>::twoPi;
    }

    inline float getNextSample ()
    {
        auto sample = computeWaveform (phase, shape);
        phase += angleDelta;
        return sample;
    }

    static inline float computeWaveform (double angle, WaveShape shape)
    {
        switch (shape)
        {
        case WaveShape::Sine:
            return static_cast<float> (std::sin (angle));

        case WaveShape::Saw:
        {
            auto p = std::fmod (angle, juce::MathConstants<double>::twoPi);
            if (p < 0.0)
                p += juce::MathConstants<double>::twoPi;
            return static_cast<float> (1.0 - p / juce::MathConstants<double>::pi);
        }

        case WaveShape::Square:
            return std::sin (angle) >= 0.0 ? 1.0f : -1.0f;

        case WaveShape::Triangle:
        {
            auto p = std::fmod (angle, juce::MathConstants<double>::twoPi);
            if (p < 0.0)
                p += juce::MathConstants<double>::twoPi;
            auto normalised = p / juce::MathConstants<double>::twoPi;
            return static_cast<float> (4.0 * std::abs (normalised - 0.5) - 1.0);
        }

        default:
            return static_cast<float> (std::sin (angle));
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Oscillator)

private:
    double phase = 0.0;
    double angleDelta = 0.0;
    double sampleRate = 44100.0;
    WaveShape shape = WaveShape::Sine;
};

} // namespace juzi
