#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include <algorithm>
#include <vector>

using juzi::Lfo;
using juzi::WaveShape;

namespace
{
std::vector<float> generate (Lfo& lfo, int numSamples)
{
    std::vector<float> samples (static_cast<size_t> (numSamples));

    for (auto& s : samples)
        s = lfo.getNextSample();

    return samples;
}

void configure (Lfo& lfo, double sampleRate, float rate, float depth, WaveShape shape)
{
    lfo.setSampleRate (sampleRate);
    lfo.setRate (rate);
    lfo.setDepth (depth);
    lfo.setShape (shape);
}
} // namespace

TEST (Lfo, IsSilentUntilDepthIsSet)
{
    Lfo lfo;
    lfo.setSampleRate (1000.0);
    lfo.setRate (5.0f);

    for (auto s : generate (lfo, 1000))
        ASSERT_FLOAT_EQ (s, 0.0f);
}

TEST (Lfo, OutputIsUnipolarAndScaledByDepth)
{
    for (auto depth : { 0.25f, 0.5f, 1.0f })
    {
        for (auto shape : { WaveShape::Sine, WaveShape::Saw, WaveShape::Square, WaveShape::Triangle })
        {
            Lfo lfo;
            configure (lfo, 1000.0, 2.0f, depth, shape);
            const auto samples = generate (lfo, 2000);
            const auto [minIt, maxIt] = std::minmax_element (samples.begin(), samples.end());

            EXPECT_GE (*minIt, 0.0f);
            EXPECT_LE (*maxIt, depth + 1.0e-6f);
            EXPECT_NEAR (*minIt, 0.0f, 0.01f * depth) << "shape " << static_cast<int> (shape);
            EXPECT_NEAR (*maxIt, depth, 0.01f * depth) << "shape " << static_cast<int> (shape);
        }
    }
}

TEST (Lfo, ZeroDepthGivesZero)
{
    Lfo lfo;
    configure (lfo, 48000.0, 7.0f, 0.0f, WaveShape::Square);

    for (auto s : generate (lfo, 48000))
        ASSERT_FLOAT_EQ (s, 0.0f);
}

TEST (Lfo, RateSetsThePeriod)
{
    // 2 Hz at a 1 kHz sample rate repeats every 500 samples.
    Lfo lfo;
    configure (lfo, 1000.0, 2.0f, 1.0f, WaveShape::Sine);
    const auto samples = generate (lfo, 1500);

    for (size_t i = 0; i < 1000; ++i)
        ASSERT_NEAR (samples[i], samples[i + 500], 1.0e-4f) << "sample " << i;

    // ...and is not periodic at half that length.
    EXPECT_GT (std::abs (samples[125] - samples[375]), 0.5f);
}

TEST (Lfo, SampleRateChangesPreserveTheRequestedRate)
{
    Lfo reference;
    configure (reference, 48000.0, 3.0f, 1.0f, WaveShape::Sine);
    const auto expected = generate (reference, 4800);

    Lfo changed;
    configure (changed, 44100.0, 3.0f, 1.0f, WaveShape::Sine);
    changed.setSampleRate (48000.0);
    const auto actual = generate (changed, 4800);

    for (size_t i = 0; i < expected.size(); ++i)
        ASSERT_FLOAT_EQ (actual[i], expected[i]);
}

TEST (Lfo, SineStartsAtMidpointAndRisesFirst)
{
    Lfo lfo;
    configure (lfo, 1000.0, 1.0f, 1.0f, WaveShape::Sine);
    const auto samples = generate (lfo, 1000);

    EXPECT_NEAR (samples[0], 0.5f, 1.0e-6f);
    EXPECT_NEAR (samples[250], 1.0f, 1.0e-3f);
    EXPECT_NEAR (samples[750], 0.0f, 1.0e-3f);
}

TEST (Lfo, SquareSwitchesBetweenZeroAndDepth)
{
    Lfo lfo;
    configure (lfo, 1000.0, 4.0f, 0.8f, WaveShape::Square);

    for (auto s : generate (lfo, 1000))
        ASSERT_TRUE (juce::approximatelyEqual (s, 0.0f) || juce::approximatelyEqual (s, 0.8f)) << s;
}

TEST (Lfo, ResetRestartsTheCycle)
{
    Lfo lfo;
    configure (lfo, 1000.0, 3.0f, 1.0f, WaveShape::Triangle);
    const auto first = generate (lfo, 100);

    generate (lfo, 77);
    lfo.reset();
    const auto again = generate (lfo, 100);

    for (size_t i = 0; i < first.size(); ++i)
        ASSERT_FLOAT_EQ (first[i], again[i]);
}

TEST (Lfo, CoversTheWholeParameterRange)
{
    // Slowest and fastest rates the parameter allows.
    for (auto rate : { 0.01f, 20.0f })
    {
        Lfo lfo;
        configure (lfo, 48000.0, rate, 1.0f, WaveShape::Sine);
        const auto samples = generate (lfo, 48000);
        const auto [minIt, maxIt] = std::minmax_element (samples.begin(), samples.end());

        EXPECT_GE (*minIt, 0.0f);
        EXPECT_LE (*maxIt, 1.0f);

        if (rate >= 1.0f)
            EXPECT_GT (*maxIt - *minIt, 0.99f); // Full cycles within one second.
        else
            EXPECT_LT (*maxIt - *minIt, 0.4f); // 1 % of a cycle barely moves.
    }
}
