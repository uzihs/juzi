#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <vector>

namespace TestHelpers
{

/** Returns true if every sample in every channel is finite (neither NaN nor Inf). */
inline bool bufferIsFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);
        for (int s = 0; s < buffer.getNumSamples(); ++s)
            if (! std::isfinite (data[s]))
                return false;
    }
    return true;
}

/** Computes the RMS level of a single channel. */
inline float rms (const juce::AudioBuffer<float>& buffer, int channel = 0)
{
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0)
        return 0.0f;

    const auto* data = buffer.getReadPointer (channel);
    double sum = 0.0;
    for (int s = 0; s < numSamples; ++s)
        sum += static_cast<double> (data[s]) * data[s];

    return static_cast<float> (std::sqrt (sum / numSamples));
}

/** Returns the frequency (Hz) of the dominant FFT bin, using the largest
 *  power-of-two window that fits within the buffer.  DC (bin 0) is skipped
 *  so that a silent DC offset does not mask the true fundamental. */
inline float fftPeakHz (const juce::AudioBuffer<float>& buffer,
                        double sampleRate,
                        int channel = 0)
{
    const int numSamples = buffer.getNumSamples();
    jassert (numSamples >= 2);

    // Largest power-of-two that fits in the buffer
    int order = 1;
    while ((1 << (order + 1)) <= numSamples)
        ++order;

    const int fftSize = 1 << order;
    juce::dsp::FFT fft (order);

    // performFrequencyOnlyForwardTransform expects a buffer of 2 * fftSize:
    // real samples in [0..fftSize-1], zeros in [fftSize..2*fftSize-1].
    std::vector<float> fftData (static_cast<size_t> (2 * fftSize), 0.0f);
    const auto* src = buffer.getReadPointer (channel);
    for (int i = 0; i < fftSize; ++i)
        fftData[static_cast<size_t> (i)] = src[i];

    fft.performFrequencyOnlyForwardTransform (fftData.data());

    // Find the magnitude peak, skipping DC (bin 0)
    int peakBin = 1;
    float peakMag = 0.0f;
    for (int bin = 1; bin <= fftSize / 2; ++bin)
    {
        const float mag = fftData[static_cast<size_t> (bin)];
        if (mag > peakMag)
        {
            peakMag = mag;
            peakBin = bin;
        }
    }

    return static_cast<float> (peakBin * sampleRate / fftSize);
}

} // namespace TestHelpers
