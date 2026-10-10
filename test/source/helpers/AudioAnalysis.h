#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace juzi::test
{

// A read-only window into one channel of a buffer.
struct SignalView
{
    const float* data = nullptr;
    int numSamples = 0;
};

// The samples of `channel` between two times (seconds), clamped to the buffer.
SignalView view (const juce::AudioBuffer<float>& buffer, double sampleRate,
                 double startSeconds, double endSeconds, int channel = 0);

// The whole channel.
SignalView view (const juce::AudioBuffer<float>& buffer, int channel = 0);

// ── Time-domain measurements ───────────────────────────────────────────────────

bool allFinite (const juce::AudioBuffer<float>& buffer);
bool containsDenormals (const juce::AudioBuffer<float>& buffer);
bool isSilent (const juce::AudioBuffer<float>& buffer, float threshold = 0.0f);
bool channelsAreIdentical (const juce::AudioBuffer<float>& buffer);

float peak (const juce::AudioBuffer<float>& buffer);
float peak (const float* data, int numSamples);
double rms (const float* data, int numSamples);
double mean (const float* data, int numSamples);

// Largest |x[n] - x[n-1]|.
float maxAbsStep (const float* data, int numSamples);

// Largest |x[n] - 2x[n-1] + x[n-2]|. The second difference is a steep high-pass filter: smooth
// signals give tiny values while a discontinuity (click, pop, zipper step) shows up at roughly
// its full size. Comparing transition regions against a steady-state region detects clicks.
float maxSecondDifference (const float* data, int numSamples);

// Index of the first/last sample whose magnitude exceeds threshold, or -1.
int firstSampleAbove (const float* data, int numSamples, float threshold);
int lastSampleAbove (const float* data, int numSamples, float threshold);

// One value per window of `windowSize` samples (non-overlapping).
std::vector<float> peakEnvelope (const float* data, int numSamples, int windowSize);
std::vector<float> rmsEnvelope (const float* data, int numSamples, int windowSize);

// Mean frequency from rising zero crossings (with sub-sample interpolation). Best for signals
// with one crossing per period, e.g. sines.
double zeroCrossingFrequency (const float* data, int numSamples, double sampleRate);

double gainToDb (double gain);

// Interval from referenceHz to frequencyHz in cents (100 cents = one equal-tempered semitone).
double centsBetween (double frequencyHz, double referenceHz);

inline float peak (SignalView s)                    { return peak (s.data, s.numSamples); }
inline double rms (SignalView s)                    { return rms (s.data, s.numSamples); }
inline double mean (SignalView s)                   { return mean (s.data, s.numSamples); }
inline float maxAbsStep (SignalView s)              { return maxAbsStep (s.data, s.numSamples); }
inline float maxSecondDifference (SignalView s)     { return maxSecondDifference (s.data, s.numSamples); }
inline int firstSampleAbove (SignalView s, float t) { return firstSampleAbove (s.data, s.numSamples, t); }
inline int lastSampleAbove (SignalView s, float t)  { return lastSampleAbove (s.data, s.numSamples, t); }
inline std::vector<float> peakEnvelope (SignalView s, int windowSize) { return peakEnvelope (s.data, s.numSamples, windowSize); }
inline std::vector<float> rmsEnvelope (SignalView s, int windowSize)  { return rmsEnvelope (s.data, s.numSamples, windowSize); }
inline double zeroCrossingFrequency (SignalView s, double sampleRate) { return zeroCrossingFrequency (s.data, s.numSamples, sampleRate); }

// ── Frequency-domain measurements ─────────────────────────────────────────────

// Power spectrum of a Blackman-Harris windowed signal, zero-padded to a power of two.
class Spectrum
{
public:
    Spectrum (const float* data, int numSamples, double sampleRate);
    Spectrum (SignalView signal, double rate) : Spectrum (signal.data, signal.numSamples, rate) {}

    double getSampleRate() const noexcept { return sampleRate; }
    double getBinWidthHz() const noexcept { return binWidthHz; }

    // Half width of the window's main lobe; a pure tone's energy is spread over ±this.
    double getLobeHalfWidthHz() const noexcept { return lobeHalfWidthHz; }

    // Interpolated frequency of the strongest peak within [minHz, maxHz].
    double peakFrequency (double minHz, double maxHz) const;

    // Power of a tone at frequencyHz (sum over its main lobe), linear and in dB.
    double tonePower (double frequencyHz) const;
    double toneDb (double frequencyHz) const;

    // Level of harmonic `n` of f0 relative to the fundamental, in dB.
    double harmonicLevelDb (double f0, int harmonic) const;

    // Total harmonic distortion (harmonics 2..numHarmonics relative to the fundamental), in dB.
    double thdDb (double f0, int numHarmonics) const;

    // Power that is not close to any harmonic of f0, relative to the total power, in dB.
    // Measures aliasing, noise and spurious tones.
    double inharmonicPowerDb (double f0) const;

    double bandPower (double lowHz, double highHz) const;
    double bandPowerDb (double lowHz, double highHz) const;
    double totalPower() const;

    double spectralCentroid (double minHz, double maxHz) const;

private:
    int binForFrequency (double frequencyHz) const;

    std::vector<double> power;
    double sampleRate = 0.0;
    double binWidthHz = 0.0;
    double lobeHalfWidthHz = 0.0;
};

} // namespace juzi::test
