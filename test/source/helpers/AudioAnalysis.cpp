#include "AudioAnalysis.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace juzi::test
{

SignalView view (const juce::AudioBuffer<float>& buffer, double sampleRate, double startSeconds, double endSeconds,
                 int channel)
{
    const auto total = buffer.getNumSamples ();
    const auto start = std::clamp (static_cast<int> (std::lround (startSeconds * sampleRate)), 0, total);
    const auto end = std::clamp (static_cast<int> (std::lround (endSeconds * sampleRate)), start, total);
    return {buffer.getReadPointer (channel) + start, end - start};
}

SignalView view (const juce::AudioBuffer<float>& buffer, int channel)
{
    return {buffer.getReadPointer (channel), buffer.getNumSamples ()};
}

bool allFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels (); ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);

        for (int i = 0; i < buffer.getNumSamples (); ++i)
            if (!std::isfinite (data[i]))
                return false;
    }

    return true;
}

bool containsDenormals (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels (); ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);

        for (int i = 0; i < buffer.getNumSamples (); ++i)
            if (std::fpclassify (data[i]) == FP_SUBNORMAL)
                return true;
    }

    return false;
}

bool isSilent (const juce::AudioBuffer<float>& buffer, float threshold)
{
    for (int ch = 0; ch < buffer.getNumChannels (); ++ch)
        if (peak (buffer.getReadPointer (ch), buffer.getNumSamples ()) > threshold)
            return false;

    return true;
}

bool channelsAreIdentical (const juce::AudioBuffer<float>& buffer)
{
    const auto bytes = sizeof (float) * static_cast<size_t> (buffer.getNumSamples ());

    for (int ch = 1; ch < buffer.getNumChannels (); ++ch)
        if (std::memcmp (buffer.getReadPointer (0), buffer.getReadPointer (ch), bytes) != 0)
            return false;

    return true;
}

float peak (const juce::AudioBuffer<float>& buffer)
{
    float result = 0.0f;

    for (int ch = 0; ch < buffer.getNumChannels (); ++ch)
        result = std::max (result, peak (buffer.getReadPointer (ch), buffer.getNumSamples ()));

    return result;
}

float peak (const float* data, int numSamples)
{
    float result = 0.0f;

    for (int i = 0; i < numSamples; ++i)
        result = std::max (result, std::abs (data[i]));

    return result;
}

double rms (const float* data, int numSamples)
{
    if (numSamples <= 0)
        return 0.0;

    double sum = 0.0;

    for (int i = 0; i < numSamples; ++i)
        sum += static_cast<double> (data[i]) * static_cast<double> (data[i]);

    return std::sqrt (sum / numSamples);
}

double mean (const float* data, int numSamples)
{
    if (numSamples <= 0)
        return 0.0;

    double sum = 0.0;

    for (int i = 0; i < numSamples; ++i)
        sum += static_cast<double> (data[i]);

    return sum / numSamples;
}

float maxAbsStep (const float* data, int numSamples)
{
    float result = 0.0f;

    for (int i = 1; i < numSamples; ++i)
        result = std::max (result, std::abs (data[i] - data[i - 1]));

    return result;
}

float maxSecondDifference (const float* data, int numSamples)
{
    float result = 0.0f;

    for (int i = 2; i < numSamples; ++i)
        result = std::max (result, std::abs (data[i] - 2.0f * data[i - 1] + data[i - 2]));

    return result;
}

int firstSampleAbove (const float* data, int numSamples, float threshold)
{
    for (int i = 0; i < numSamples; ++i)
        if (std::abs (data[i]) > threshold)
            return i;

    return -1;
}

int lastSampleAbove (const float* data, int numSamples, float threshold)
{
    for (int i = numSamples; --i >= 0;)
        if (std::abs (data[i]) > threshold)
            return i;

    return -1;
}

std::vector<float> peakEnvelope (const float* data, int numSamples, int windowSize)
{
    std::vector<float> result;

    for (int start = 0; start + windowSize <= numSamples; start += windowSize)
        result.push_back (peak (data + start, windowSize));

    return result;
}

std::vector<float> rmsEnvelope (const float* data, int numSamples, int windowSize)
{
    std::vector<float> result;

    for (int start = 0; start + windowSize <= numSamples; start += windowSize)
        result.push_back (static_cast<float> (rms (data + start, windowSize)));

    return result;
}

double zeroCrossingFrequency (const float* data, int numSamples, double sampleRate)
{
    double firstCrossing = -1.0;
    double lastCrossing = -1.0;
    int numCrossings = 0;

    for (int i = 1; i < numSamples; ++i)
    {
        if (data[i - 1] < 0.0f && data[i] >= 0.0f)
        {
            const auto fraction = static_cast<double> (-data[i - 1]) / static_cast<double> (data[i] - data[i - 1]);
            const auto position = (i - 1) + fraction;

            if (numCrossings == 0)
                firstCrossing = position;

            lastCrossing = position;
            ++numCrossings;
        }
    }

    if (numCrossings < 2)
        return 0.0;

    return (numCrossings - 1) * sampleRate / (lastCrossing - firstCrossing);
}

double gainToDb (double gain)
{
    return 20.0 * std::log10 (std::max (gain, 1.0e-15));
}

double centsBetween (double frequencyHz, double referenceHz)
{
    return 1200.0 * std::log2 (frequencyHz / referenceHz);
}

// ── Spectrum ──────────────────────────────────────────────────────────────────

Spectrum::Spectrum (const float* data, int numSamples, double rate) : sampleRate (rate)
{
    jassert (numSamples > 8);

    // Zero-pad to at least twice the length for finer peak interpolation.
    int order = 1;
    while ((1 << order) < 2 * numSamples)
        ++order;

    const auto fftSize = 1 << order;
    std::vector<float> fftData (static_cast<size_t> (2 * fftSize), 0.0f);

    // 4-term Blackman-Harris: -92 dB side lobes, main lobe ±4 bins.
    constexpr double a0 = 0.35875, a1 = 0.48829, a2 = 0.14128, a3 = 0.01168;
    const auto twoPi = juce::MathConstants<double>::twoPi;
    const auto denominator = static_cast<double> (numSamples - 1);
    double windowEnergy = 0.0;

    for (int n = 0; n < numSamples; ++n)
    {
        const auto phase = twoPi * n / denominator;
        const auto w = a0 - a1 * std::cos (phase) + a2 * std::cos (2.0 * phase) - a3 * std::cos (3.0 * phase);
        windowEnergy += w * w;
        fftData[static_cast<size_t> (n)] = static_cast<float> (data[n] * w);
    }

    juce::dsp::FFT fft (order);
    fft.performRealOnlyForwardTransform (fftData.data (), true);

    // Scale so that a full-scale sine reads as 1.0 (0 dB) once its main lobe is summed.
    const auto scale = 4.0 / (static_cast<double> (fftSize) * windowEnergy);
    const auto numBins = fftSize / 2 + 1;
    power.resize (static_cast<size_t> (numBins));

    for (int k = 0; k < numBins; ++k)
    {
        const auto re = static_cast<double> (fftData[static_cast<size_t> (2 * k)]);
        const auto im = static_cast<double> (fftData[static_cast<size_t> (2 * k + 1)]);
        power[static_cast<size_t> (k)] = (re * re + im * im) * scale;
    }

    binWidthHz = sampleRate / fftSize;
    lobeHalfWidthHz = 4.0 * sampleRate / numSamples;
}

int Spectrum::binForFrequency (double frequencyHz) const
{
    const auto bin = static_cast<int> (std::lround (frequencyHz / binWidthHz));
    return std::clamp (bin, 0, static_cast<int> (power.size ()) - 1);
}

double Spectrum::peakFrequency (double minHz, double maxHz) const
{
    const auto first = std::max (1, binForFrequency (minHz));
    const auto last = std::min (static_cast<int> (power.size ()) - 2, binForFrequency (maxHz));

    auto best = first;
    for (int k = first; k <= last; ++k)
        if (power[static_cast<size_t> (k)] > power[static_cast<size_t> (best)])
            best = k;

    // Parabolic interpolation on the log spectrum (very accurate for Blackman-Harris).
    const auto alpha = std::log (power[static_cast<size_t> (best - 1)] + 1.0e-300);
    const auto beta = std::log (power[static_cast<size_t> (best)] + 1.0e-300);
    const auto gamma = std::log (power[static_cast<size_t> (best + 1)] + 1.0e-300);
    const auto curvature = alpha - 2.0 * beta + gamma;
    const auto delta = std::abs (curvature) > 1.0e-12 ? 0.5 * (alpha - gamma) / curvature : 0.0;

    return (best + std::clamp (delta, -0.5, 0.5)) * binWidthHz;
}

double Spectrum::tonePower (double frequencyHz) const
{
    return bandPower (frequencyHz - lobeHalfWidthHz, frequencyHz + lobeHalfWidthHz);
}

double Spectrum::toneDb (double frequencyHz) const
{
    return 10.0 * std::log10 (std::max (tonePower (frequencyHz), 1.0e-30));
}

double Spectrum::harmonicLevelDb (double f0, int harmonic) const
{
    return toneDb (f0 * harmonic) - toneDb (f0);
}

double Spectrum::thdDb (double f0, int numHarmonics) const
{
    double harmonicsPower = 0.0;

    for (int n = 2; n <= numHarmonics; ++n)
        if (f0 * n + lobeHalfWidthHz < sampleRate * 0.5)
            harmonicsPower += tonePower (f0 * n);

    return 10.0 * std::log10 (std::max (harmonicsPower, 1.0e-30) / std::max (tonePower (f0), 1.0e-30));
}

double Spectrum::inharmonicPowerDb (double f0) const
{
    const auto nyquist = sampleRate * 0.5;
    const auto total = bandPower (lobeHalfWidthHz, nyquist);
    double harmonic = 0.0;

    for (int n = 1; f0 * n < nyquist; ++n)
        harmonic += tonePower (f0 * n);

    const auto inharmonic = std::max (total - harmonic, 1.0e-30);
    return 10.0 * std::log10 (inharmonic / std::max (total, 1.0e-30));
}

double Spectrum::bandPower (double lowHz, double highHz) const
{
    const auto first = binForFrequency (std::max (0.0, lowHz));
    const auto last = binForFrequency (highHz);
    double sum = 0.0;

    for (int k = first; k <= last; ++k)
        sum += power[static_cast<size_t> (k)];

    return sum;
}

double Spectrum::bandPowerDb (double lowHz, double highHz) const
{
    return 10.0 * std::log10 (std::max (bandPower (lowHz, highHz), 1.0e-30));
}

double Spectrum::totalPower () const
{
    return bandPower (0.0, sampleRate * 0.5);
}

double Spectrum::spectralCentroid (double minHz, double maxHz) const
{
    const auto first = binForFrequency (minHz);
    const auto last = binForFrequency (maxHz);
    double weighted = 0.0;
    double sum = 0.0;

    for (int k = first; k <= last; ++k)
    {
        weighted += k * binWidthHz * power[static_cast<size_t> (k)];
        sum += power[static_cast<size_t> (k)];
    }

    return sum > 0.0 ? weighted / sum : 0.0;
}

} // namespace juzi::test
