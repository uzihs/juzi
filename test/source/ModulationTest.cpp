#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <cmath>

namespace
{
using namespace juzi::test;
using juzi::WaveShape;

constexpr double sampleRate = 48000.0;
constexpr int note = 60;

void loadSine (SynthHarness& harness)
{
    harness.loadInit();
    harness.setChoice ("oscShape1", static_cast<int> (WaveShape::Sine));
    harness.setParameter ("attack1", 0.01f);
    harness.setParameter ("decay1", 0.01f);
    harness.setParameter ("sustain1", 1.0f);
    harness.setParameter ("release1", 0.01f);
    harness.setParameter ("outputVolume", 1.0f);
}

double windowRms (const juce::AudioBuffer<float>& audio, double from, double to)
{
    return rms (view (audio, sampleRate, from, to));
}
} // namespace

TEST (Modulation, LfoVcaRateDepthAndAmountStayWithinExpectedGainBounds)
{
    for (const auto shape : { WaveShape::Sine, WaveShape::Square })
    {
        SCOPED_TRACE (shape == WaveShape::Sine ? "sine" : "square");

        auto render = [shape] (float rate, float depth, float amount)
        {
            SynthHarness harness (sampleRate);
            loadSine (harness);
            harness.setParameter ("lfoRate1", rate);
            harness.setParameter ("lfoDepth1", depth);
            harness.setChoice ("lfoShape1", static_cast<int> (shape));
            harness.setParameter ("modLFO1ToVCA", amount);
            return harness.render (1.0, { noteOn (0.0, note) });
        };

        const auto dry = render (2.0f, 1.0f, 0.0f);
        const auto quietDepth = render (2.0f, 0.25f, 1.0f);
        const auto fullDepth = render (2.0f, 1.0f, 1.0f);
        const auto slower = render (1.0f, 1.0f, 1.0f);

        for (const auto* signal : { &quietDepth, &fullDepth, &slower })
        {
            EXPECT_TRUE (allFinite (*signal));
            EXPECT_LE (peak (*signal), peak (dry) + 1.0e-6f);
        }

        EXPECT_LT (windowRms (fullDepth, 0.15, 0.35), windowRms (dry, 0.15, 0.35));
        EXPECT_GT (std::abs (windowRms (quietDepth, 0.15, 0.35)
                           - windowRms (dry, 0.15, 0.35)),
                   std::abs (windowRms (fullDepth, 0.15, 0.35)
                           - windowRms (dry, 0.15, 0.35)));
        EXPECT_NE (windowRms (slower, 0.1, 0.4), windowRms (fullDepth, 0.1, 0.4));
    }
}

TEST (Modulation, NegativeVcaAmountsNeverBoost)
{
    for (const auto amount : { -1.0f, -0.5f, -0.01f })
    {
        SynthHarness harness (sampleRate);
        loadSine (harness);
        harness.setParameter ("lfoRate1", 7.0f);
        harness.setParameter ("lfoDepth1", 1.0f);
        harness.setParameter ("modLFO1ToVCA", amount);
        const auto output = harness.render (0.5, { noteOn (0.0, note) });
        EXPECT_LE (peak (output), 1.0f);
        EXPECT_TRUE (allFinite (output));
    }
}

TEST (Modulation, Adsr2SweepsFilterAndNegativeFilterAmountDarkens)
{
    auto render = [] (float amount)
    {
        SynthHarness harness (sampleRate);
        loadSine (harness);
        harness.setChoice ("oscShape1", static_cast<int> (WaveShape::Saw));
        harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
        harness.setParameter ("cutoff", 4000.0f);
        harness.setParameter ("attack2", 0.5f);
        harness.setParameter ("decay2", 0.1f);
        harness.setParameter ("sustain2", 0.0f);
        harness.setParameter ("release2", 0.1f);
        harness.setParameter ("modADSR2ToFilter", amount);
        return harness.render (0.5, { noteOn (0.0, note) });
    };

    const auto dry = render (0.0f);
    const auto positiveSweep = render (1.0f);
    const auto negativeSweep = render (-1.0f);
    const Spectrum drySpectrum (view (dry, sampleRate, 0.05, 0.45), sampleRate);
    const Spectrum positiveEarly (view (positiveSweep, sampleRate, 0.05, 0.15), sampleRate);
    const Spectrum positiveLate (view (positiveSweep, sampleRate, 0.35, 0.45), sampleRate);
    const Spectrum negativeEarly (view (negativeSweep, sampleRate, 0.05, 0.15), sampleRate);

    EXPECT_GT (positiveLate.spectralCentroid (20.0, 20000.0),
               positiveEarly.spectralCentroid (20.0, 20000.0));
    EXPECT_LT (negativeEarly.spectralCentroid (20.0, 20000.0),
               drySpectrum.spectralCentroid (20.0, 20000.0));

    SynthHarness lfoHarness (sampleRate);
    loadSine (lfoHarness);
    lfoHarness.setChoice ("oscShape1", static_cast<int> (WaveShape::Saw));
    lfoHarness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
    lfoHarness.setParameter ("cutoff", 2000.0f);
    lfoHarness.setParameter ("lfoRate1", 4.0f);
    lfoHarness.setParameter ("lfoDepth1", 1.0f);
    lfoHarness.setParameter ("modLFO1ToFilter", 1.0f);
    const auto lfoOutput = lfoHarness.render (1.0, { noteOn (0.0, note) });
    const Spectrum lfoSpectrum (view (lfoOutput, sampleRate, 0.0, 1.0), sampleRate);
    const auto centroid = lfoSpectrum.spectralCentroid (20.0, 20000.0);
    EXPECT_GT (centroid, 0.0);
    EXPECT_TRUE (allFinite (lfoOutput));
}

TEST (Modulation, ZeroAmountsHaveNoEffect)
{
    SynthHarness dryHarness (sampleRate), zeroHarness (sampleRate);
    loadSine (dryHarness);
    loadSine (zeroHarness);
    zeroHarness.setParameter ("lfoRate1", 20.0f);
    zeroHarness.setParameter ("lfoDepth1", 1.0f);
    zeroHarness.setParameter ("modLFO1ToVCA", 0.0f);
    zeroHarness.setParameter ("modLFO1ToFilter", 0.0f);

    const auto dry = dryHarness.render (0.25, { noteOn (0.0, note) });
    const auto zero = zeroHarness.render (0.25, { noteOn (0.0, note) });
    EXPECT_EQ (peak (dry), peak (zero));
    EXPECT_EQ (rms (view (dry)), rms (view (zero)));
}

TEST (Modulation, ClampedModulationSumsStayFinite)
{
    SynthHarness harness (sampleRate);
    loadSine (harness);
    harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
    harness.setParameter ("cutoff", 1000.0f);
    for (int source = 0; source < juzi::numModSources; ++source)
    {
        const auto sourceName = juzi::modSourceNames[source];
        harness.setParameter ("mod" + sourceName + "ToVCA", source % 2 == 0 ? 1.0f : -1.0f);
        harness.setParameter ("mod" + sourceName + "ToFilter", source % 2 == 0 ? 1.0f : -1.0f);
        if (source >= 2)
        {
            const auto index = source - 2;
            harness.setParameter (juzi::Parameters::lfoRateId (index), 20.0f);
            harness.setParameter (juzi::Parameters::lfoDepthId (index), 1.0f);
        }
    }

    const auto output = harness.render (2.0, { noteOn (0.0, 24), noteOn (0.1, 96) });
    EXPECT_TRUE (allFinite (output));
    EXPECT_LT (peak (output), 16.0f);
}

TEST (Modulation, LfoRestartsOnEachNote)
{
    SynthHarness harness (sampleRate);
    loadSine (harness);
    harness.setParameter ("lfoRate1", 3.0f);
    harness.setParameter ("lfoDepth1", 1.0f);
    harness.setParameter ("modLFO1ToVCA", 1.0f);
    harness.setParameter ("release1", 0.01f);

    const auto secondStart = harness.secondsToSamples (0.2);
    const auto output = harness.render (0.4,
        { noteOn (0.0, note), noteOff (0.1, note), noteOn (0.2, note), noteOff (0.3, note) });
    float maxDifference = 0.0f;

    for (int i = 0; i < harness.secondsToSamples (0.08); ++i)
        maxDifference = std::max (maxDifference, std::abs (output.getSample (0, i)
                                                          - output.getSample (0, secondStart + i)));

    EXPECT_LT (maxDifference, 1.0e-6f);
}
