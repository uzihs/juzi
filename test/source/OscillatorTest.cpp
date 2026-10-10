#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"

#include <cmath>
#include <vector>

using juzi::Oscillator;
using juzi::WaveShape;

namespace
{
constexpr double pi = juce::MathConstants<double>::pi;
constexpr double twoPi = juce::MathConstants<double>::twoPi;

const std::vector<WaveShape> allShapes{WaveShape::Sine, WaveShape::Saw, WaveShape::Square, WaveShape::Triangle};

std::vector<float> generate (Oscillator& osc, int numSamples)
{
    std::vector<float> samples (static_cast<size_t> (numSamples));

    for (auto& s : samples)
        s = osc.getNextSample ();

    return samples;
}

std::vector<float> generate (WaveShape shape, double frequency, double sampleRate, int numSamples)
{
    Oscillator osc;
    osc.setSampleRate (sampleRate);
    osc.setFrequency (frequency);
    osc.setShape (shape);
    return generate (osc, numSamples);
}
} // namespace

TEST (Oscillator, SineMatchesStdSin)
{
    for (double angle = -10.0; angle < 10.0; angle += 0.137)
        EXPECT_NEAR (Oscillator::computeWaveform (angle, WaveShape::Sine), std::sin (angle), 1.0e-6)
            << "angle " << angle;
}

TEST (Oscillator, SawRampsDownFromPlusOneToMinusOneEachCycle)
{
    EXPECT_NEAR (Oscillator::computeWaveform (0.0, WaveShape::Saw), 1.0f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (pi / 2.0, WaveShape::Saw), 0.5f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (pi, WaveShape::Saw), 0.0f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (twoPi - 1.0e-9, WaveShape::Saw), -1.0f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (twoPi, WaveShape::Saw), 1.0f, 1.0e-6);

    // Negative phases wrap into the same cycle.
    EXPECT_NEAR (Oscillator::computeWaveform (-pi / 2.0, WaveShape::Saw), -0.5f, 1.0e-6);
}

TEST (Oscillator, SquareIsHighForFirstHalfCycleAndLowForSecond)
{
    EXPECT_FLOAT_EQ (Oscillator::computeWaveform (0.0, WaveShape::Square), 1.0f);
    EXPECT_FLOAT_EQ (Oscillator::computeWaveform (pi / 2.0, WaveShape::Square), 1.0f);
    EXPECT_FLOAT_EQ (Oscillator::computeWaveform (pi - 0.01, WaveShape::Square), 1.0f);
    EXPECT_FLOAT_EQ (Oscillator::computeWaveform (pi + 0.01, WaveShape::Square), -1.0f);
    EXPECT_FLOAT_EQ (Oscillator::computeWaveform (1.5 * pi, WaveShape::Square), -1.0f);
}

TEST (Oscillator, TriangleFallsFromPlusOneToMinusOneAndBack)
{
    EXPECT_NEAR (Oscillator::computeWaveform (0.0, WaveShape::Triangle), 1.0f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (pi / 2.0, WaveShape::Triangle), 0.0f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (pi, WaveShape::Triangle), -1.0f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (1.5 * pi, WaveShape::Triangle), 0.0f, 1.0e-6);
    EXPECT_NEAR (Oscillator::computeWaveform (-pi / 2.0, WaveShape::Triangle), 0.0f, 1.0e-6);
}

TEST (Oscillator, AllShapesStayWithinUnitRange)
{
    for (auto shape : allShapes)
    {
        for (double angle = -1000.0; angle < 1000.0; angle += 0.0731)
        {
            const auto value = Oscillator::computeWaveform (angle, shape);
            ASSERT_TRUE (std::isfinite (value));
            ASSERT_LE (std::abs (value), 1.0f) << "shape " << static_cast<int> (shape) << " angle " << angle;
        }
    }
}

TEST (Oscillator, AllShapesArePeriodic)
{
    for (auto shape : allShapes)
        for (double angle = 0.05; angle < twoPi; angle += 0.3)
            EXPECT_NEAR (Oscillator::computeWaveform (angle, shape),
                         Oscillator::computeWaveform (angle + 7.0 * twoPi, shape), 1.0e-5)
                << "shape " << static_cast<int> (shape) << " angle " << angle;
}

TEST (Oscillator, StartsAtPhaseZeroAndResetRestartsTheCycle)
{
    for (auto shape : allShapes)
    {
        Oscillator osc;
        osc.setSampleRate (48000.0);
        osc.setFrequency (1234.0);
        osc.setShape (shape);

        const auto first = osc.getNextSample ();
        EXPECT_FLOAT_EQ (first, Oscillator::computeWaveform (0.0, shape));

        generate (osc, 1001);
        osc.reset ();
        EXPECT_FLOAT_EQ (osc.getNextSample (), first);
    }
}

TEST (Oscillator, GeneratesTheRequestedFrequencyAtCommonSampleRates)
{
    for (auto sampleRate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0})
    {
        for (auto frequency : {27.5, 440.0, 1000.0, 4186.0})
        {
            const auto samples = generate (WaveShape::Sine, frequency, sampleRate, static_cast<int> (sampleRate));
            const auto measured =
                juzi::test::zeroCrossingFrequency (samples.data (), static_cast<int> (samples.size ()), sampleRate);
            EXPECT_NEAR (measured, frequency, frequency * 1.0e-5) << sampleRate << " Hz sample rate";
        }
    }
}

TEST (Oscillator, ShapeChangeKeepsThePhase)
{
    Oscillator osc;
    osc.setSampleRate (48000.0);
    osc.setFrequency (440.0);
    osc.setShape (WaveShape::Sine);
    generate (osc, 100);

    // After 100 samples the phase is 100 * delta; a new shape continues from there.
    const auto expectedPhase = 100.0 * 440.0 * twoPi / 48000.0;
    osc.setShape (WaveShape::Saw);
    EXPECT_NEAR (osc.getNextSample (), Oscillator::computeWaveform (expectedPhase, WaveShape::Saw), 1.0e-5);
}

TEST (Oscillator, WaveformsHaveNoSignificantDcOffset)
{
    // 480 Hz at 48 kHz is exactly 100 samples per cycle.
    for (auto shape : allShapes)
    {
        const auto samples = generate (shape, 480.0, 48000.0, 4800);
        EXPECT_NEAR (juzi::test::mean (samples.data (), static_cast<int> (samples.size ())), 0.0, 0.03)
            << "shape " << static_cast<int> (shape);
    }
}

TEST (Oscillator, PhaseStaysAccurateDuringVeryLongNotes)
{
    constexpr double sampleRate = 48000.0;
    constexpr double frequency = 440.0;

    Oscillator osc;
    osc.setSampleRate (sampleRate);
    osc.setFrequency (frequency);

    // Two minutes of continuous playback, then measure one more second.
    for (int i = 0; i < static_cast<int> (sampleRate) * 120; ++i)
        osc.getNextSample ();

    const auto samples = generate (osc, static_cast<int> (sampleRate));
    const auto measured =
        juzi::test::zeroCrossingFrequency (samples.data (), static_cast<int> (samples.size ()), sampleRate);
    EXPECT_NEAR (measured, frequency, 1.0e-3);
    EXPECT_NEAR (juzi::test::peak (samples.data (), static_cast<int> (samples.size ())), 1.0f, 1.0e-3f);
}
