#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <cmath>
#include <limits>

// The amplitude envelopes as heard at the output. The probe patch plays a square wave (every
// sample is +1 or -1) at full velocity and volume, so |output| is exactly the VCA gain.

namespace
{
using namespace juzi::test;

constexpr double sampleRate = 48000.0;
constexpr int note = 60;

struct Adsr
{
    float attack = 0.01f;
    float decay = 0.01f;
    float sustain = 1.0f;
    float release = 0.01f;
};

void setEnvelope (SynthHarness& harness, int number, Adsr adsr)
{
    const auto suffix = juce::String (number);
    harness.setParameter ("attack" + suffix, adsr.attack);
    harness.setParameter ("decay" + suffix, adsr.decay);
    harness.setParameter ("sustain" + suffix, adsr.sustain);
    harness.setParameter ("release" + suffix, adsr.release);
}

// Init (ADSR 1 drives the VCA) with a square wave at full volume.
void loadProbe (SynthHarness& harness, Adsr adsr1 = {})
{
    harness.loadInit();
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Square));
    harness.setParameter ("outputVolume", 1.0f);
    setEnvelope (harness, 1, adsr1);
}

float gainAt (const juce::AudioBuffer<float>& output, int sample)
{
    return std::abs (output.getSample (0, sample));
}

float minMagnitude (SignalView signal)
{
    auto result = std::numeric_limits<float>::max();

    for (int i = 0; i < signal.numSamples; ++i)
        result = std::min (result, std::abs (signal.data[i]));

    return result;
}

// Samples from note-on until the gain first reaches full level.
int attackSamples (const juce::AudioBuffer<float>& output)
{
    return firstSampleAbove (view (output), 1.0f - 1.0e-6f) + 1;
}

// Samples from the peak until the gain first falls to the sustain level.
int decaySamples (const juce::AudioBuffer<float>& output, float sustain)
{
    const auto peakIndex = attackSamples (output) - 1;

    for (int i = peakIndex; i < output.getNumSamples(); ++i)
        if (gainAt (output, i) <= sustain + 1.0e-6f)
            return i - peakIndex;

    return -1;
}

// Samples from the note-off until the last non-zero sample.
int releaseSamples (const juce::AudioBuffer<float>& output, int noteOffSample)
{
    return lastSampleAbove (view (output), 0.0f) + 1 - noteOffSample;
}

// juce::ADSR accumulates a float increment per sample, so long stages drift by a fraction of
// a percent (a 5 s decay takes about 0.5 % longer); 1 % is far below what can be heard.
double timeTolerance (double expectedSamples)
{
    return std::max (2.0, 0.01 * expectedSamples);
}
} // namespace

TEST (Envelope, AttackRisesLinearlyToFullLevelInTheAttackTime)
{
    for (const auto attack : { 0.01f, 0.1f, 1.0f, 5.0f })
    {
        SCOPED_TRACE ("attack " + juce::String (attack));
        SynthHarness harness;
        loadProbe (harness, { .attack = attack });
        const auto output = harness.render (attack + 0.1, { noteOn (0.0, note) });
        const auto expected = attack * sampleRate;

        EXPECT_NEAR (gainAt (output, 0), 1.0 / expected, 0.01 / expected);
        EXPECT_NEAR (attackSamples (output), expected, timeTolerance (expected));
        EXPECT_FLOAT_EQ (peak (view (output)), 1.0f);

        for (const auto fraction : { 0.25, 0.5, 0.75 })
            EXPECT_NEAR (gainAt (output, static_cast<int> (fraction * expected) - 1), fraction, 0.01) << fraction;
    }
}

TEST (Envelope, DecayFallsToTheSustainLevelInTheDecayTime)
{
    for (const auto decay : { 0.01f, 0.1f, 1.0f, 5.0f })
    {
        SCOPED_TRACE ("decay " + juce::String (decay));
        constexpr auto sustain = 0.25f;
        SynthHarness harness;
        loadProbe (harness, { .decay = decay, .sustain = sustain });
        const auto output = harness.render (0.01 + decay + 0.1, { noteOn (0.0, note) });
        const auto expected = decay * sampleRate;

        EXPECT_NEAR (decaySamples (output, sustain), expected, timeTolerance (expected));

        const auto halfway = attackSamples (output) + static_cast<int> (expected / 2);
        EXPECT_NEAR (gainAt (output, halfway), 0.5 * (1.0 + sustain), 0.01);
    }
}

TEST (Envelope, SustainHoldsItsLevelExactly)
{
    for (const auto sustain : { 0.0f, 0.1f, 0.5f, 0.8f, 1.0f })
    {
        SCOPED_TRACE ("sustain " + juce::String (sustain));
        SynthHarness harness;
        loadProbe (harness, { .sustain = sustain });
        const auto output = harness.render (1.0, { noteOn (0.0, note) });
        const auto held = view (output, sampleRate, 0.1, 1.0);

        EXPECT_FLOAT_EQ (peak (held), sustain);
        EXPECT_FLOAT_EQ (minMagnitude (held), sustain);
    }
}

TEST (Envelope, ReleaseFallsToSilenceInTheReleaseTime)
{
    for (const auto release : { 0.01f, 0.1f, 1.0f, 5.0f })
    {
        for (const auto sustain : { 0.8f, 0.2f })
        {
            SCOPED_TRACE ("release " + juce::String (release) + ", sustain " + juce::String (sustain));
            SynthHarness harness;
            loadProbe (harness, { .sustain = sustain, .release = release });
            const auto noteOffSample = harness.secondsToSamples (0.5);
            const auto output = harness.render (0.5 + release + 0.1, { noteOn (0.0, note), noteOff (0.5, note) });
            const auto expected = release * sampleRate;

            // The release always takes the release time, whatever level it starts from.
            EXPECT_NEAR (releaseSamples (output, noteOffSample), expected, timeTolerance (expected));
            EXPECT_FLOAT_EQ (gainAt (output, noteOffSample - 1), sustain);
            EXPECT_NEAR (gainAt (output, noteOffSample + static_cast<int> (expected / 2)), 0.5 * sustain, 0.01);
        }
    }
}

TEST (Envelope, ParameterChangesApplyFromTheNextNote)
{
    // Changing the envelope of a sounding note would make it jump (and click), so the
    // parameters are picked up when the next note starts.
    SynthHarness harness;
    loadProbe (harness, { .sustain = 0.5f, .release = 0.2f });
    const auto start = harness.render (0.5, { noteOn (0.0, note) });
    EXPECT_FLOAT_EQ (gainAt (start, start.getNumSamples() - 1), 0.5f);

    setEnvelope (harness, 1, { .attack = 1.0f, .decay = 1.0f, .sustain = 0.9f, .release = 2.0f });
    const auto held = harness.render (0.5);
    EXPECT_FLOAT_EQ (peak (view (held)), 0.5f);
    EXPECT_FLOAT_EQ (minMagnitude (view (held)), 0.5f);

    const auto released = harness.render (0.5, { noteOff (0.0, note) });
    EXPECT_NEAR (releaseSamples (released, 0), 0.2 * sampleRate, timeTolerance (0.2 * sampleRate));

    const auto next = harness.render (2.5, { noteOn (0.0, note) });
    EXPECT_NEAR (attackSamples (next), 1.0 * sampleRate, timeTolerance (1.0 * sampleRate));
    EXPECT_NEAR (decaySamples (next, 0.9f), 1.0 * sampleRate, timeTolerance (1.0 * sampleRate));
    EXPECT_FLOAT_EQ (gainAt (next, next.getNumSamples() - 1), 0.9f);
}

TEST (Envelope, Adsr2ShapesTheVcaWhenRouted)
{
    SynthHarness harness;
    loadProbe (harness, { .attack = 2.0f }); // would be clearly audible if ADSR 1 still drove the VCA
    harness.setParameter ("modADSR1ToVCA", 0.0f);
    harness.setParameter ("modADSR2ToVCA", 1.0f);
    setEnvelope (harness, 2, { .attack = 0.2f, .decay = 0.2f, .sustain = 0.5f, .release = 0.3f });

    const auto noteOffSample = harness.secondsToSamples (1.0);
    const auto output = harness.render (1.5, { noteOn (0.0, note), noteOff (1.0, note) });

    EXPECT_NEAR (attackSamples (output), 0.2 * sampleRate, timeTolerance (0.2 * sampleRate));
    EXPECT_NEAR (decaySamples (output, 0.5f), 0.2 * sampleRate, timeTolerance (0.2 * sampleRate));
    EXPECT_FLOAT_EQ (gainAt (output, noteOffSample - 1), 0.5f);
    EXPECT_NEAR (releaseSamples (output, noteOffSample), 0.3 * sampleRate, timeTolerance (0.3 * sampleRate));
}

TEST (Envelope, TwoEnvelopesOnTheVcaMultiply)
{
    auto render = [] (float adsr1Amount, float adsr2Amount)
    {
        SynthHarness harness;
        loadProbe (harness, { .attack = 0.2f, .decay = 0.2f, .sustain = 0.5f, .release = 0.3f });
        setEnvelope (harness, 2, { .attack = 0.05f, .decay = 0.5f, .sustain = 0.3f, .release = 0.6f });
        harness.setParameter ("modADSR1ToVCA", adsr1Amount);
        harness.setParameter ("modADSR2ToVCA", adsr2Amount);
        return harness.render (2.0, { noteOn (0.0, note), noteOff (1.0, note) });
    };

    const auto adsr1 = render (1.0f, 0.0f);
    const auto adsr2 = render (0.0f, 1.0f);
    const auto both = render (1.0f, 1.0f);
    float maxError = 0.0f;

    for (int i = 0; i < both.getNumSamples(); ++i)
        maxError = std::max (maxError, std::abs (gainAt (both, i) - gainAt (adsr1, i) * gainAt (adsr2, i)));

    EXPECT_LT (maxError, 1.0e-6f);
    EXPECT_GT (rms (view (both)), 0.05);
}

TEST (Envelope, NoteOffDuringTheAttackReleasesFromTheCurrentLevel)
{
    constexpr auto attack = 1.0f;
    constexpr auto release = 0.5f;
    SynthHarness harness;
    loadProbe (harness, { .attack = attack, .release = release });

    const auto noteOffSample = harness.secondsToSamples (0.4);
    const auto output = harness.render (1.0, { noteOn (0.0, note), noteOff (0.4, note) });

    // Neither a jump down nor a jump up at the note-off: the gain changes by at most one
    // attack or release step per sample.
    const auto largestStep = static_cast<float> (std::max (1.0 / (attack * sampleRate), 0.4 / (release * sampleRate)));

    for (int i = noteOffSample - 10; i < noteOffSample + 10; ++i)
        EXPECT_LE (std::abs (gainAt (output, i + 1) - gainAt (output, i)), largestStep * 1.01f) << "sample " << i;

    EXPECT_NEAR (peak (view (output)), 0.4, 0.001);
    EXPECT_NEAR (releaseSamples (output, noteOffSample), release * sampleRate, timeTolerance (release * sampleRate));
}

TEST (Envelope, TimesDoNotDependOnTheSampleRate)
{
    constexpr auto attack = 0.3f;
    constexpr auto release = 0.5f;

    for (const auto rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        SCOPED_TRACE (juce::String (rate) + " Hz");
        SynthHarness harness (rate);
        loadProbe (harness, { .attack = attack, .sustain = 0.6f, .release = release });

        const auto noteOffSample = harness.secondsToSamples (1.0);
        const auto output = harness.render (1.6, { noteOn (0.0, note), noteOff (1.0, note) });

        EXPECT_NEAR (attackSamples (output) / rate, attack, 0.001);
        EXPECT_NEAR (releaseSamples (output, noteOffSample) / rate, release, 0.001);
    }
}
