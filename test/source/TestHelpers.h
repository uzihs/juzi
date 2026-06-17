#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace juzi::test
{

// Returns true if every sample in the buffer is a finite number (no NaN, no Inf).
inline bool bufferIsFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite (data[sample]))
                return false;
    }

    return true;
}

// Largest absolute sample value across all channels (0 for an empty buffer).
inline float bufferMaxMagnitude (const juce::AudioBuffer<float>& buffer)
{
    float maxMagnitude = 0.0f;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            maxMagnitude = juce::jmax (maxMagnitude, std::abs (data[sample]));
    }

    return maxMagnitude;
}

// Returns true if any sample is a denormal (subnormal) float, which can leak from
// decaying tails and cause CPU spikes on the audio thread.
inline bool bufferHasDenormal (const juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (std::fpclassify (data[sample]) == FP_SUBNORMAL)
                return true;
    }

    return false;
}

} // namespace juzi::test
