#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// End-to-end signal quality: what the processor produces for a held note, measured like a
// test bench would (pitch, spectrum, level, noise floor).

namespace
{
using namespace juzi::test;
using juzi::WaveShape;

constexpr double sampleRate = 48000.0;
constexpr int a3 = 57; // 220 Hz: every harmonic analysed is far below Nyquist

// Init reaches its sustain level after 0.2 s; the analysis uses the steady part after that.
constexpr double steadyStart = 0.2;
constexpr double steadyEnd = 1.2;

struct Note
{
    int number = a3;
    float velocity = 1.0f;
    double seconds = steadyEnd;
    double rate = sampleRate;
};

// Renders one held note from the Init patch after `configure` has adjusted it. Every render
// uses a new processor so that no voice from an earlier render is still sounding.
template <typename Configure> juce::AudioBuffer<float> renderInit (Configure&& configure, Note note = {})
{
    SynthHarness harness (note.rate);
    harness.loadInit ();
    configure (harness);
    return harness.render (note.seconds, {noteOn (0.0, note.number, note.velocity)});
}

juce::AudioBuffer<float> renderInit (Note note = {})
{
    return renderInit ([] (SynthHarness&) {}, note);
}

auto withShape (WaveShape shape)
{
    return [shape] (SynthHarness& harness) { harness.setChoice ("oscShape1", static_cast<int> (shape)); };
}

SignalView steady (const juce::AudioBuffer<float>& output, double rate = sampleRate)
{
    return view (output, rate, steadyStart, steadyEnd);
}

double noteHz (int note)
{
    return juce::MidiMessage::getMidiNoteInHertz (note);
}

double harmonicDb (int n)
{
    return gainToDb (1.0 / n);
}
} // namespace

TEST (SoundQuality, PitchIsWithinOneCentAcrossNotesAndSampleRates)
{
    for (const auto rate : {44100.0, 48000.0, 96000.0})
    {
        for (const auto note : {21, 45, 69, 93, 108})
        {
            SCOPED_TRACE (juce::String (rate) + " Hz, note " + juce::String (note));
            const auto output = renderInit ({.number = note, .rate = rate});
            const auto measured = zeroCrossingFrequency (steady (output, rate), rate);
            EXPECT_NEAR (centsBetween (measured, noteHz (note)), 0.0, 1.0);
        }
    }
}

TEST (SoundQuality, SineIsPure)
{
    const Spectrum spectrum (steady (renderInit ()), sampleRate);
    EXPECT_LT (spectrum.thdDb (noteHz (a3), 10), -90.0);
    EXPECT_LT (spectrum.inharmonicPowerDb (noteHz (a3)), -80.0);
}

TEST (SoundQuality, SawHasEveryHarmonicAtOneOverN)
{
    const Spectrum spectrum (steady (renderInit (withShape (WaveShape::Saw))), sampleRate);

    for (int n = 2; n <= 10; ++n)
        EXPECT_NEAR (spectrum.harmonicLevelDb (noteHz (a3), n), harmonicDb (n), 0.1) << "harmonic " << n;
}

TEST (SoundQuality, SquareHasOddHarmonicsAtOneOverN)
{
    const Spectrum spectrum (steady (renderInit (withShape (WaveShape::Square))), sampleRate);

    for (int n = 2; n <= 10; ++n)
    {
        if (n % 2 == 1)
            EXPECT_NEAR (spectrum.harmonicLevelDb (noteHz (a3), n), harmonicDb (n), 0.1) << "harmonic " << n;
        else
            EXPECT_LT (spectrum.harmonicLevelDb (noteHz (a3), n), -80.0) << "harmonic " << n;
    }
}

TEST (SoundQuality, TriangleHasOddHarmonicsAtOneOverNSquared)
{
    const Spectrum spectrum (steady (renderInit (withShape (WaveShape::Triangle))), sampleRate);

    for (int n = 2; n <= 10; ++n)
    {
        if (n % 2 == 1)
            EXPECT_NEAR (spectrum.harmonicLevelDb (noteHz (a3), n), 2.0 * harmonicDb (n), 0.1) << "harmonic " << n;
        else
            EXPECT_LT (spectrum.harmonicLevelDb (noteHz (a3), n), -80.0) << "harmonic " << n;
    }
}

TEST (SoundQuality, NoWaveformHasADcOffset)
{
    for (const auto shape : {WaveShape::Sine, WaveShape::Saw, WaveShape::Square, WaveShape::Triangle})
    {
        SCOPED_TRACE (juzi::waveShapeNames[static_cast<int> (shape)]);
        const auto output = renderInit (withShape (shape));
        const auto signal = steady (output);
        EXPECT_LT (gainToDb (std::abs (mean (signal)) / rms (signal)), -50.0);
    }
}

TEST (SoundQuality, VelocityScalesTheLevelLinearly)
{
    const auto full = rms (steady (renderInit ()));

    for (const auto velocity : {0.1f, 0.5f, 0.9f})
    {
        // MIDI carries 7-bit velocities, so compare against the velocity the synth receives.
        const auto received = juce::MidiMessage::noteOn (1, a3, velocity).getFloatVelocity ();
        const auto level = rms (steady (renderInit ({.velocity = velocity})));
        EXPECT_NEAR (gainToDb (level / full), gainToDb (received), 0.01) << velocity;
    }
}

TEST (SoundQuality, OutputVolumeScalesTheLevelInDecibels)
{
    auto withVolume = [] (float volumeDb)
    { return [volumeDb] (SynthHarness& harness) { harness.setParameter ("outputVolume", volumeDb); }; };

    const auto full = rms (steady (renderInit (withVolume (0.0f))));

    for (const auto volumeDb : {-60.0f, -20.0f, -6.0f, 0.0f})
        EXPECT_NEAR (gainToDb (rms (steady (renderInit (withVolume (volumeDb)))) / full), volumeDb, 0.01)
            << volumeDb << " dB";
}

TEST (SoundQuality, MixerLevelsScaleAndSumLinearly)
{
    auto render = [] (float level1, float level2)
    {
        return renderInit (
            [=] (SynthHarness& harness)
            {
                harness.setChoice ("oscShape1", static_cast<int> (WaveShape::Saw));
                harness.setChoice ("oscShape2", static_cast<int> (WaveShape::Square));
                harness.setParameter ("oscLevel1", level1);
                harness.setParameter ("oscLevel2", level2);
            });
    };

    const auto saw = rms (steady (render (1.0f, 0.0f)));
    const auto square = rms (steady (render (0.0f, 1.0f)));
    EXPECT_NEAR (gainToDb (rms (steady (render (0.25f, 0.0f))) / saw), gainToDb (0.25), 0.01);
    EXPECT_NEAR (gainToDb (rms (steady (render (0.0f, 0.5f))) / square), gainToDb (0.5), 0.01);
    EXPECT_TRUE (isSilent (render (0.0f, 0.0f)));

    const auto sawPart = render (0.6f, 0.0f);
    const auto squarePart = render (0.0f, 0.4f);
    const auto mix = render (0.6f, 0.4f);
    float maxError = 0.0f;

    for (int i = 0; i < mix.getNumSamples (); ++i)
        maxError = std::max (maxError,
                             std::abs (mix.getSample (0, i) - sawPart.getSample (0, i) - squarePart.getSample (0, i)));

    EXPECT_LT (maxError, 1.0e-6f);
}

TEST (SoundQuality, NoiseIsWhiteAndScalesWithItsLevel)
{
    // The noise generator is randomly seeded, so every margin is many standard deviations wide.
    auto renderNoise = [] (float level)
    {
        return renderInit (
            [level] (SynthHarness& harness)
            {
                harness.setParameter ("oscLevel1", 0.0f);
                harness.setParameter ("noiseLevel", level);
            },
            {.seconds = 2.2});
    };

    const auto output = renderNoise (1.0f);
    const auto signal = view (output, sampleRate, 0.2, 2.2);
    const Spectrum spectrum (signal, sampleRate);

    auto densityDb = [&spectrum] (double low, double high)
    { return 10.0 * std::log10 (spectrum.bandPower (low, high) / (high - low)); };

    const auto reference = densityDb (1000.0, 5000.0);
    EXPECT_NEAR (densityDb (100.0, 1000.0), reference, 1.0);
    EXPECT_NEAR (densityDb (5000.0, 20000.0), reference, 1.0);
    EXPECT_LT (std::abs (mean (signal)), 0.02 * rms (signal));

    // Uniform noise in [-1, 1] has an RMS of 1/sqrt(3); Init's sustain and volume are both 0.8.
    EXPECT_NEAR (gainToDb (rms (signal)), gainToDb (0.8 * 0.8 / std::sqrt (3.0)), 0.2);

    const auto quieter = renderNoise (0.5f);
    EXPECT_NEAR (gainToDb (rms (view (quieter, sampleRate, 0.2, 2.2)) / rms (signal)), gainToDb (0.5), 0.2);
}

TEST (SoundQuality, ResultsDoNotDependOnTheSampleRate)
{
    // A saw through the low-pass filter: oscillator, envelope and filter all scale with the rate.
    auto measure = [] (double rate)
    {
        const auto output = renderInit (
            [] (SynthHarness& harness)
            {
                harness.setChoice ("oscShape1", static_cast<int> (WaveShape::Saw));
                harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
                harness.setParameter ("cutoff", 1000.0f);
            },
            {.rate = rate});

        const Spectrum spectrum (steady (output, rate), rate);
        std::vector<double> levels{gainToDb (rms (steady (output, rate)))};

        for (int n = 1; n <= 8; ++n)
            levels.push_back (spectrum.toneDb (noteHz (a3) * n));

        return levels;
    };

    const auto reference = measure (48000.0);

    for (const auto rate : {44100.0, 96000.0})
    {
        const auto levels = measure (rate);
        ASSERT_EQ (levels.size (), reference.size ());

        for (size_t i = 0; i < levels.size (); ++i)
            EXPECT_NEAR (levels[i], reference[i], 0.2)
                << rate << " Hz, " << (i == 0 ? "RMS" : "harmonic " + std::to_string (i));
    }
}

TEST (SoundQuality, ALongNoteStaysStable)
{
    constexpr int a5 = 81; // 880 Hz
    const auto output = renderInit ({.number = a5, .seconds = 30.0});

    ASSERT_TRUE (allFinite (output));
    EXPECT_FALSE (containsDenormals (output));

    const auto early = view (output, sampleRate, 1.0, 2.0);
    const auto late = view (output, sampleRate, 29.0, 30.0);
    EXPECT_NEAR (centsBetween (zeroCrossingFrequency (late, sampleRate), zeroCrossingFrequency (early, sampleRate)),
                 0.0, 0.1);
    EXPECT_NEAR (gainToDb (rms (late) / rms (early)), 0.0, 0.01);
    EXPECT_LT (Spectrum (late, sampleRate).thdDb (noteHz (a5), 10), -90.0);
}

TEST (SoundQuality, TwoNotesDoNotIntermodulate)
{
    constexpr int e4 = 64;
    SynthHarness harness;
    harness.loadInit ();
    harness.setParameter ("outputVolume", -12.0f);
    const auto output = harness.render (steadyEnd, {noteOn (0.0, a3, 1.0f), noteOn (0.0, e4, 1.0f)});
    const Spectrum spectrum (steady (output), sampleRate);

    const auto f1 = noteHz (a3);
    const auto f2 = noteHz (e4);
    const auto toneLevel = spectrum.toneDb (f1);
    EXPECT_NEAR (spectrum.toneDb (f2), toneLevel, 0.01);

    for (const auto product : {f2 - f1, f1 + f2, 2.0 * f1 - f2, 2.0 * f2 - f1})
        EXPECT_LT (spectrum.toneDb (product), toneLevel - 90.0) << product << " Hz";
}

TEST (SoundQuality, ChannelsAreIdentical)
{
    SynthHarness harness;
    harness.loadInit ();
    harness.setChoice ("oscShape1", static_cast<int> (WaveShape::Saw));
    harness.setParameter ("oscLevel2", 0.5f);
    harness.setParameter ("noiseLevel", 0.3f);
    harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::BandPass));
    harness.setParameter ("modLFO1ToFilter", 0.5f);
    harness.setParameter ("modLFO2ToVCA", 0.5f);

    const auto output = harness.render (
        1.0, {noteOn (0.0, 48, 0.9f), noteOn (0.0, 55, 0.7f), noteOn (0.1, 64, 0.5f), noteOff (0.6, 55)});

    ASSERT_EQ (output.getNumChannels (), 2);
    EXPECT_GT (rms (view (output)), 0.01);
    EXPECT_TRUE (channelsAreIdentical (output));
}
