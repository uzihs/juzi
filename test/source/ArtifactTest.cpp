#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <random>
#include <vector>

namespace
{
using namespace juzi::test;

constexpr double sampleRate = 48000.0;
constexpr int note = 60;

void loadPatch (SynthHarness& harness)
{
    harness.loadInit();
    harness.setParameter ("attack1", 0.02f);
    harness.setParameter ("decay1", 0.01f);
    harness.setParameter ("sustain1", 0.8f);
    harness.setParameter ("release1", 0.05f);
    harness.setParameter ("release2", 0.05f);
    harness.setParameter ("outputVolume", 1.0f);
}

float secondDifferenceAround (const juce::AudioBuffer<float>& audio, int centre, int radius)
{
    return maxSecondDifference (audio.getReadPointer (0) + centre - radius, radius * 2);
}
} // namespace

TEST (Artifact, NoteTransitionsStayNearSteadyStateSecondDifference)
{
    for (const auto& events : {
             std::vector<TimedMidi> { noteOn (0.0, note), noteOff (0.5, note) },
             std::vector<TimedMidi> { noteOn (0.0, note), noteOff (0.0002, note) },
             std::vector<TimedMidi> { noteOn (0.0, note), noteOn (0.4, 64), noteOff (0.7, note), noteOff (0.7, 64) },
             std::vector<TimedMidi> { noteOn (0.0, note), noteOff (0.2, note), noteOn (0.3, note), noteOff (0.6, note) },
             std::vector<TimedMidi> { noteOn (0.0, note), noteOff (0.2, note), noteOn (0.3, note), noteOff (0.6, note) } })
    {
        SynthHarness harness (sampleRate);
        loadPatch (harness);
        const auto output = harness.render (0.9, events);
        ASSERT_TRUE (allFinite (output));

        const auto steady = maxSecondDifference (view (output, sampleRate, 0.12, 0.18));
        for (const auto& event : events)
        {
            if (! event.message.isNoteOnOrOff())
                continue;

            const auto centre = harness.secondsToSamples (event.timeSeconds);
            if (centre < 4 || centre + 4 >= output.getNumSamples())
                continue;
            EXPECT_LE (secondDifferenceAround (output, centre, 3), steady * 2.0f + 0.02f)
                << "transition at " << event.timeSeconds;
        }
    }
}

TEST (Artifact, OutputIsExactlySilentAfterBothReleasesFinish)
{
    SynthHarness harness (sampleRate);
    loadPatch (harness);
    const auto output = harness.render (1.0, { noteOn (0.0, note), noteOff (0.2, note) });
    EXPECT_EQ (peak (view (output, sampleRate, 0.26, 1.0)), 0.0f);
}

TEST (Artifact, LongReleasesDoNotProduceDenormals)
{
    SynthHarness harness (sampleRate);
    loadPatch (harness);
    harness.setParameter ("release1", 5.0f);
    harness.setParameter ("release2", 5.0f);
    const auto output = harness.render (7.0, { noteOn (0.0, note), noteOff (1.0, note) });
    EXPECT_TRUE (allFinite (output));
    EXPECT_FALSE (containsDenormals (output));
    EXPECT_EQ (peak (view (output, sampleRate, 6.1, 7.0)), 0.0f);
}

TEST (Artifact, SeededMidiAndParameterFuzzingStaysBoundedAndSettlesToSilence)
{
    constexpr unsigned seed = 0x5eed1234;
    std::mt19937 random (seed);
    std::uniform_real_distribution<float> amount (-1.0f, 1.0f);
    std::uniform_int_distribution<int> noteNumber (24, 96);
    std::uniform_int_distribution<int> velocity (1, 127);
    std::vector<TimedMidi> events;
    double time = 0.0;

    for (int i = 0; i < 180; ++i)
    {
        const auto key = noteNumber (random);
        events.push_back (noteOn (time, key, static_cast<float> (velocity (random)) / 127.0f));
        time += 0.005;
        events.push_back (noteOff (time, key));
        time += 0.005;
    }

    SynthHarness harness (sampleRate);
    loadPatch (harness);
    for (const auto& parameter : { "modADSR1ToVCA", "modADSR2ToVCA", "modLFO1ToVCA", "modLFO2ToVCA",
                                   "modADSR1ToFilter", "modADSR2ToFilter", "modLFO1ToFilter", "modLFO2ToFilter" })
        harness.setParameter (parameter, amount (random));
    harness.setParameter ("lfoRate1", 20.0f);
    harness.setParameter ("lfoRate2", 20.0f);
    harness.setParameter ("lfoDepth1", 1.0f);
    harness.setParameter ("lfoDepth2", 1.0f);
    const auto settledAt = time + 5.1;
    const auto output = harness.render (settledAt + 0.1, events);
    const auto finalTail = view (output, sampleRate, settledAt, settledAt + 0.1);

    EXPECT_TRUE (allFinite (output)) << "seed " << seed;
    EXPECT_FALSE (containsDenormals (output));
    EXPECT_LT (peak (output), 32.0f);
    EXPECT_EQ (peak (finalTail), 0.0f);
}
