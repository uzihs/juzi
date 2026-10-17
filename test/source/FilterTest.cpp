#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// The voice filter heard through the whole processor: a 12 dB/octave state-variable filter
// (juce::dsp::StateVariableTPTFilter at a resonance of 1/sqrt(2)).

namespace
{
using namespace juzi::test;
using juzi::FilterType;
using juzi::WaveShape;

constexpr double sampleRate = 48000.0;
constexpr int a2 = 45; // 110 Hz
constexpr std::array filterTypes{FilterType::LowPass, FilterType::HighPass, FilterType::BandPass};

juce::String nameOf (FilterType type)
{
    return juzi::filterTypeNames[static_cast<int> (type)];
}

struct Patch
{
    FilterType type = FilterType::Off;
    float cutoff = 2000.0f;
    WaveShape shape = WaveShape::Saw;
    int note = a2;
    double seconds = 1.2;
    double rate = sampleRate;
};

void loadPatch (SynthHarness& harness, const Patch& patch)
{
    harness.loadInit ();
    harness.setParameter ("outputVolume", -12.0f);
    harness.setChoice ("oscShape1", static_cast<int> (patch.shape));
    harness.setChoice ("filterType", static_cast<int> (patch.type));
    harness.setParameter ("cutoff", patch.cutoff);
}

juce::AudioBuffer<float> renderNote (const Patch& patch)
{
    SynthHarness harness (patch.rate);
    loadPatch (harness, patch);
    return harness.render (patch.seconds, {noteOn (0.0, patch.note)});
}

// After Init's attack and decay, and long after the filter has settled.
SignalView steady (const juce::AudioBuffer<float>& output, double rate = sampleRate)
{
    return view (output, rate, 0.2, 1.2);
}

double noteHz (int note)
{
    return juce::MidiMessage::getMidiNoteInHertz (note);
}

// The magnitude response of the prewarped bilinear (TPT) state-variable filter.
double designResponseDb (FilterType type, double frequency, double cutoff, double rate)
{
    const auto pi = juce::MathConstants<double>::pi;
    const auto omega = std::tan (pi * frequency / rate) / std::tan (pi * cutoff / rate);
    const auto denominator = std::sqrt (1.0 + std::pow (omega, 4.0));

    switch (type)
    {
    case FilterType::Off:
        return 0.0;
    case FilterType::LowPass:
        return gainToDb (1.0 / denominator);
    case FilterType::HighPass:
        return gainToDb (omega * omega / denominator);
    case FilterType::BandPass:
        return gainToDb (omega / denominator);
    }

    return 0.0;
}

float maxDifference (const juce::AudioBuffer<float>& a, int startA, const juce::AudioBuffer<float>& b, int numSamples)
{
    float result = 0.0f;

    for (int i = 0; i < numSamples; ++i)
        result = std::max (result, std::abs (a.getSample (0, startA + i) - b.getSample (0, i)));

    return result;
}
} // namespace

TEST (Filter, OffLeavesTheSignalUnfiltered)
{
    const auto lowCutoff = renderNote ({.cutoff = 20.0f});
    const auto highCutoff = renderNote ({.cutoff = 20000.0f});
    EXPECT_EQ (maxDifference (lowCutoff, 0, highCutoff, lowCutoff.getNumSamples ()), 0.0f);

    // The saw keeps its 1/n harmonics all the way up.
    const Spectrum spectrum (steady (lowCutoff), sampleRate);

    for (int n = 2; n <= 40; ++n)
        EXPECT_NEAR (spectrum.harmonicLevelDb (noteHz (a2), n), gainToDb (1.0 / n), 0.1) << "harmonic " << n;
}

TEST (Filter, ResponseFollowsTheTwelveDecibelPerOctaveDesign)
{
    constexpr auto cutoff = 880.0f;
    const Spectrum unfiltered (steady (renderNote ({})), sampleRate);

    for (const auto type : filterTypes)
    {
        SCOPED_TRACE (nameOf (type));
        const Spectrum filtered (steady (renderNote ({.type = type, .cutoff = cutoff})), sampleRate);

        for (int n = 1; n <= 40; ++n)
        {
            const auto frequency = noteHz (a2) * n;
            const auto expected = designResponseDb (type, frequency, cutoff, sampleRate);

            if (expected > -60.0)
            {
                EXPECT_NEAR (filtered.toneDb (frequency) - unfiltered.toneDb (frequency), expected, 0.2)
                    << frequency << " Hz";
            }
        }
    }
}

TEST (Filter, AttenuatesWhereExpected)
{
    // A 440 Hz sine with the cutoff at, two octaves above and two octaves below it.
    constexpr int a4 = 69;
    const auto reference = rms (steady (renderNote ({.shape = WaveShape::Sine, .note = a4})));

    auto levelDb = [reference] (FilterType type, float cutoff)
    {
        const auto output = renderNote ({.type = type, .cutoff = cutoff, .shape = WaveShape::Sine, .note = a4});
        return gainToDb (rms (steady (output)) / reference);
    };

    EXPECT_NEAR (levelDb (FilterType::LowPass, 1760.0f), 0.0, 0.1);
    EXPECT_NEAR (levelDb (FilterType::LowPass, 440.0f), -3.0, 0.1);
    EXPECT_NEAR (levelDb (FilterType::LowPass, 110.0f), -24.0, 0.5);

    EXPECT_NEAR (levelDb (FilterType::HighPass, 110.0f), 0.0, 0.1);
    EXPECT_NEAR (levelDb (FilterType::HighPass, 440.0f), -3.0, 0.1);
    EXPECT_NEAR (levelDb (FilterType::HighPass, 1760.0f), -24.0, 0.5);

    EXPECT_NEAR (levelDb (FilterType::BandPass, 440.0f), -3.0, 0.1);
    EXPECT_NEAR (levelDb (FilterType::BandPass, 110.0f), -12.0, 0.5);
    EXPECT_NEAR (levelDb (FilterType::BandPass, 1760.0f), -12.0, 0.5);
}

TEST (Filter, SpectralCentroidRisesWithTheCutoff)
{
    constexpr int a1 = 33; // 55 Hz: a dense set of harmonics

    for (const auto type : filterTypes)
    {
        SCOPED_TRACE (nameOf (type));
        double previous = 0.0;

        for (const auto cutoff : {50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 19000.0f})
        {
            const auto output = renderNote ({.type = type, .cutoff = cutoff, .note = a1});
            const auto centroid = Spectrum (steady (output), sampleRate).spectralCentroid (20.0, 24000.0);
            EXPECT_GT (centroid, previous) << "cutoff " << cutoff;
            previous = centroid;
        }
    }
}

TEST (Filter, StableAtExtremeCutoffs)
{
    for (const auto rate : {44100.0, 48000.0, 96000.0})
    {
        for (const auto type : filterTypes)
        {
            for (const auto cutoff : {20.0f, 20000.0f})
            {
                SCOPED_TRACE (juce::String (rate) + " Hz, " + nameOf (type) + ", cutoff " + juce::String (cutoff));
                SynthHarness harness (rate);
                loadPatch (harness, {.type = type, .cutoff = cutoff});
                harness.setParameter ("noiseLevel", 1.0f);
                const auto output =
                    harness.render (1.0, {noteOn (0.0, 21), noteOn (0.0, 108), noteOff (0.5, 21), noteOff (0.5, 108)});

                ASSERT_TRUE (allFinite (output));
                EXPECT_FALSE (containsDenormals (output));
                EXPECT_LT (peak (view (output)), 10.0f); // an unstable filter diverges far beyond this
            }
        }
    }
}

TEST (Filter, StableUnderFastModulation)
{
    for (const auto type : filterTypes)
    {
        SCOPED_TRACE (nameOf (type));
        SynthHarness harness;
        loadPatch (harness, {.type = type, .cutoff = 1000.0f});
        harness.setParameter ("noiseLevel", 1.0f);

        // Square and sine LFOs at the maximum rate and depth, and a snappy envelope, all
        // pushing the cutoff across its whole range.
        harness.setParameter ("lfoRate1", 20.0f);
        harness.setParameter ("lfoDepth1", 1.0f);
        harness.setChoice ("lfoShape1", static_cast<int> (WaveShape::Square));
        harness.setParameter ("lfoRate2", 17.0f);
        harness.setParameter ("lfoDepth2", 1.0f);
        harness.setParameter ("attack2", 0.01f);
        harness.setParameter ("decay2", 0.05f);
        harness.setParameter ("sustain2", 0.0f);
        harness.setParameter ("modLFO1ToFilter", 1.0f);
        harness.setParameter ("modLFO2ToFilter", -1.0f);
        harness.setParameter ("modADSR2ToFilter", 1.0f);

        const auto output = harness.render (2.0, {noteOn (0.0, 36), noteOn (0.3, 60), noteOn (0.6, 84),
                                                  noteOff (1.5, 36), noteOff (1.5, 60), noteOff (1.5, 84)});

        ASSERT_TRUE (allFinite (output));
        EXPECT_FALSE (containsDenormals (output));
        EXPECT_GT (rms (view (output)), 0.01);
        EXPECT_LT (peak (view (output)), 10.0f);
    }
}

TEST (Filter, NotesDoNotDependOnPreviousNotes)
{
    // The filter state is reset at every note-on, so a voice that has just played a loud,
    // bright note sounds exactly like a fresh one.
    for (const auto type : filterTypes)
    {
        SCOPED_TRACE (nameOf (type));
        const Patch patch{.type = type, .cutoff = 500.0f, .seconds = 0.5};
        const auto fresh = renderNote (patch);

        SynthHarness harness;
        loadPatch (harness, patch);
        harness.setParameter ("release1", 0.05f);
        harness.setParameter ("release2", 0.05f);

        const auto noteStart = harness.secondsToSamples (1.0);
        const auto output = harness.render (1.5, {noteOn (0.0, 96), noteOff (0.5, 96), noteOn (1.0, patch.note)});

        EXPECT_GT (peak (view (output, sampleRate, 0.0, 0.5)), 0.01f);
        EXPECT_EQ (peak (view (output, sampleRate, 0.7, 1.0)), 0.0f);
        EXPECT_EQ (maxDifference (output, noteStart, fresh, fresh.getNumSamples ()), 0.0f);
    }
}
