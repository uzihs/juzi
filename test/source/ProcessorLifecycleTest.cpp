#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <vector>

// The processor as a host sees it: what it declares, how it copes with any sample rate, block size
// or buffer shape a host may use, and that separate instances never share state.

namespace
{
using juzi::test::noteOff;
using juzi::test::noteOn;
using juzi::test::SynthHarness;
using juzi::test::TimedMidi;

constexpr int a4 = 69;
constexpr double a4Hz = 440.0;

// Largest sample difference between two equally sized buffers.
float maxDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    float result = 0.0f;

    for (int ch = 0; ch < std::min (a.getNumChannels (), b.getNumChannels ()); ++ch)
        for (int i = 0; i < std::min (a.getNumSamples (), b.getNumSamples ()); ++i)
            result = std::max (result, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));

    return result;
}

// A patch that exercises the whole voice except the LFOs: two oscillators, ADSR 2 sweeping a
// low-pass filter and ADSR 1 on the VCA.
void loadVoicePathPatch (SynthHarness& harness)
{
    harness.loadInit ();
    harness.setChoice ("oscShape1", 1); // saw
    harness.setChoice ("oscShape2", 2); // square
    harness.setParameter ("oscLevel1", 0.6f);
    harness.setParameter ("oscLevel2", 0.3f);
    harness.setChoice ("filterType", 1); // low-pass
    harness.setParameter ("cutoff", 800.0f);
    harness.setParameter ("modADSR2ToFilter", 0.5f);
}

// Renders on several processors in turn, block by block, the way a host runs two instances on one
// audio thread. Events must be given in samples here, so both instances see identical timing.
struct Instance
{
    SynthHarness* harness = nullptr;
    std::vector<std::pair<int, juce::MidiMessage>> events; // sample position, message
    juce::AudioBuffer<float> output;
};

void renderInterleaved (std::vector<Instance*> instances, int numSamples, int blockSize)
{
    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;

    for (auto* instance : instances)
    {
        instance->output.setSize (2, numSamples);
        instance->output.clear ();
    }

    for (int start = 0; start < numSamples; start += blockSize)
    {
        const auto length = std::min (blockSize, numSamples - start);

        for (auto* instance : instances)
        {
            midi.clear ();

            for (const auto& [position, message] : instance->events)
                if (position >= start && position < start + length)
                    midi.addEvent (message, position - start);

            block.setSize (2, length, false, false, true);
            instance->harness->processBlock (block, midi);

            for (int ch = 0; ch < 2; ++ch)
                instance->output.copyFrom (ch, start, block, ch, 0, length);
        }
    }
}

std::vector<TimedMidi> toTimedMidi (const Instance& instance, double sampleRate)
{
    std::vector<TimedMidi> result;

    for (const auto& [position, message] : instance.events)
        result.push_back ({position / sampleRate, message});

    return result;
}
} // namespace

TEST (ProcessorLifecycle, DeclaresItsCapabilities)
{
    SynthHarness harness;
    auto& processor = harness.getProcessor ();

    EXPECT_EQ (processor.getName (), juce::String ("Juzi"));
    EXPECT_TRUE (processor.acceptsMidi ());
    EXPECT_FALSE (processor.producesMidi ());
    EXPECT_FALSE (processor.isMidiEffect ());
    EXPECT_TRUE (processor.hasEditor ());

    // An instrument: no audio input, one stereo output bus.
    EXPECT_EQ (processor.getBusCount (true), 0);
    EXPECT_EQ (processor.getBusCount (false), 1);
    EXPECT_EQ (processor.getTotalNumInputChannels (), 0);
    EXPECT_EQ (processor.getTotalNumOutputChannels (), 2);
    EXPECT_EQ (processor.getChannelLayoutOfBus (false, 0), juce::AudioChannelSet::stereo ());

    // Releases end inside the voices; the plug-in reports no extra tail.
    EXPECT_DOUBLE_EQ (processor.getTailLengthSeconds (), 0.0);

    // Presets are handled by the preset manager, so hosts see a single, unnamed program.
    EXPECT_EQ (processor.getNumPrograms (), 1);
    EXPECT_EQ (processor.getCurrentProgram (), 0);
    EXPECT_TRUE (processor.getProgramName (0).isEmpty ());
}

TEST (ProcessorLifecycle, OutputIsCleanAtEverySampleRateAndBlockSize)
{
    for (const auto sampleRate : {44100.0, 48000.0, 96000.0})
    {
        for (const auto blockSize : {16, 64, 441, 512, 2048})
        {
            SCOPED_TRACE (juce::String (sampleRate) + " Hz, " + juce::String (blockSize) + "-sample blocks");

            SynthHarness harness (sampleRate, blockSize);
            harness.loadInit (); // release 0.3 s
            const auto output = harness.render (
                1.0, {noteOn (0.0, 60, 0.6f), noteOn (0.05, 67, 0.6f), noteOff (0.5, 60), noteOff (0.5, 67)});

            EXPECT_TRUE (juzi::test::allFinite (output));
            EXPECT_FALSE (juzi::test::containsDenormals (output));
            EXPECT_TRUE (juzi::test::channelsAreIdentical (output));
            EXPECT_LE (juzi::test::peak (output), 1.0f);
            EXPECT_GT (juzi::test::rms (juzi::test::view (output, sampleRate, 0.25, 0.5)), 0.1) << "inaudible";
            EXPECT_EQ (juzi::test::peak (juzi::test::view (output, sampleRate, 0.81, 1.0)), 0.0f)
                << "not silent after the release";
        }
    }
}

TEST (ProcessorLifecycle, ZeroLengthBlocksChangeNothingAndStillDeliverMidi)
{
    SynthHarness reference;
    reference.loadInit ();
    const auto expected = reference.render (0.5, {noteOn (0.0, a4)});

    SynthHarness harness;
    harness.loadInit ();

    juce::AudioBuffer<float> empty (2, 0);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, a4, 1.0f), 0);
    harness.processBlock (empty, midi); // some hosts send MIDI in empty blocks

    midi.clear ();
    auto output = harness.render (0.25);
    harness.processBlock (empty, midi);
    const auto second = harness.render (0.25);
    output.setSize (2, output.getNumSamples () + second.getNumSamples (), true);

    for (int ch = 0; ch < 2; ++ch)
        output.copyFrom (ch, harness.secondsToSamples (0.25), second, ch, 0, second.getNumSamples ());

    EXPECT_TRUE (juzi::test::allFinite (output));
    EXPECT_LE (maxDifference (output, expected), 1.0e-6f) << "an empty block lost the note-on or disturbed the voice";
}

TEST (ProcessorLifecycle, MonoBuffersGetTheLeftChannel)
{
    SynthHarness stereo;
    stereo.loadInit ();
    const auto expected = stereo.render (256.0 / 48000.0, {noteOn (0.0, a4)});

    SynthHarness harness;
    harness.loadInit ();
    juce::AudioBuffer<float> mono (1, 256);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, a4, 1.0f), 0);
    harness.processBlock (mono, midi);

    EXPECT_TRUE (juzi::test::allFinite (mono));
    EXPECT_GT (juzi::test::peak (mono), 0.0f);

    for (int i = 0; i < 256; ++i)
        ASSERT_EQ (mono.getSample (0, i), expected.getSample (0, i)) << "sample " << i;
}

TEST (ProcessorLifecycle, BlocksLargerThanPreparedAreRenderedCorrectly)
{
    SynthHarness reference (48000.0, 256);
    reference.loadInit ();
    const auto events =
        std::vector<TimedMidi>{noteOn (0.0, a4), noteOn (768.0 / 48000.0, 60), noteOff (1536.0 / 48000.0, 60)};
    const auto expected = reference.render (2048.0 / 48000.0, events);

    // Some hosts exceed the block size they announced; the output must still be right.
    SynthHarness harness (48000.0, 256);
    harness.loadInit ();
    juce::AudioBuffer<float> oversized (2, 2048);
    juce::MidiBuffer midi;
    for (const auto& event : events)
        midi.addEvent (event.message, harness.secondsToSamples (event.timeSeconds));
    harness.processBlock (oversized, midi);

    EXPECT_TRUE (juzi::test::allFinite (oversized));
    EXPECT_LE (maxDifference (oversized, expected), 1.0e-6f);
}

TEST (ProcessorLifecycle, OutputDoesNotDependOnTheBlockSize)
{
    // Events are at least 32 samples apart: juce::Synthesiser only splits blocks that finely.
    const std::vector<TimedMidi> events{noteOn (0.01, 60),       noteOn (0.13, 64, 0.7f), noteOff (0.4, 60),
                                        noteOn (0.45, 67, 0.5f), noteOff (0.6, 64),       noteOff (0.7, 67)};

    SynthHarness reference (48000.0, 1);
    loadVoicePathPatch (reference);
    const auto expected = reference.render (1.2, events);
    ASSERT_GT (juzi::test::peak (expected), 0.1f);

    const std::vector<std::vector<int>> patterns{{16}, {64}, {441}, {512}, {2048}, {1, 7, 500, 33, 128, 2048, 3, 256}};

    for (const auto& pattern : patterns)
    {
        SCOPED_TRACE ("block sizes starting with " + juce::String (pattern.front ()));
        SynthHarness harness (48000.0, *std::max_element (pattern.begin (), pattern.end ()));
        loadVoicePathPatch (harness);
        const auto output = harness.renderWithBlockSizes (1.2, events, pattern);

        EXPECT_LE (maxDifference (output, expected), 1.0e-5f);
    }
}

TEST (ProcessorLifecycle, RePreparingAndChangingTheSampleRateKeepThePitch)
{
    SynthHarness harness;
    harness.loadInit ();

    struct Setup
    {
        double sampleRate;
        int blockSize;
    };

    for (const auto setup :
         {Setup{48000.0, 256}, Setup{48000.0, 32}, Setup{96000.0, 512}, Setup{44100.0, 441}, Setup{48000.0, 128}})
    {
        SCOPED_TRACE (juce::String (setup.sampleRate) + " Hz, " + juce::String (setup.blockSize) + "-sample blocks");
        harness.prepare (setup.sampleRate, setup.blockSize);

        const auto output = harness.render (1.2, {noteOn (0.0, a4), noteOff (0.8, a4)});
        const auto frequency = juzi::test::zeroCrossingFrequency (
            juzi::test::view (output, setup.sampleRate, 0.3, 0.75), setup.sampleRate);

        EXPECT_NEAR (juzi::test::centsBetween (frequency, a4Hz), 0.0, 0.1) << frequency << " Hz";
        EXPECT_EQ (juzi::test::peak (juzi::test::view (output, setup.sampleRate, 1.11, 1.2)), 0.0f)
            << "the note did not end";
    }
}

TEST (ProcessorLifecycle, GarbageInTheOutputBufferIsCleared)
{
    SynthHarness harness;
    harness.loadInit ();

    // Hosts may hand over a buffer with anything in it, including the input signal.
    juce::AudioBuffer<float> buffer (2, 256);
    const float garbage[]{std::numeric_limits<float>::quiet_NaN (), std::numeric_limits<float>::infinity (), -1.0e30f,
                          1.0e-40f, 0.5f};

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 256; ++i)
            buffer.setSample (ch, i, garbage[static_cast<size_t> (i) % std::size (garbage)]);

    juce::MidiBuffer midi;
    harness.processBlock (buffer, midi);

    EXPECT_TRUE (juzi::test::allFinite (buffer));
    EXPECT_TRUE (juzi::test::isSilent (buffer));
}

TEST (ProcessorLifecycle, InstancesAreIndependent)
{
    constexpr double sampleRate = 48000.0;
    constexpr int numSamples = 48000;

    Instance first, second;
    first.events = {{100, juce::MidiMessage::noteOn (1, 60, 1.0f)}, {24000, juce::MidiMessage::noteOff (1, 60)}};
    second.events = {{3000, juce::MidiMessage::noteOn (1, 72, 0.7f)}, {30000, juce::MidiMessage::noteOff (1, 72)}};

    // Each instance alone.
    SynthHarness soloFirst, soloSecond;
    soloFirst.loadInit ();
    soloSecond.loadFactoryPreset ("Pluck");
    const auto expectedFirst = soloFirst.render (1.0, toTimedMidi (first, sampleRate));
    const auto expectedSecond = soloSecond.render (1.0, toTimedMidi (second, sampleRate));

    // Both together, sharing the thread, with different presets and parameters.
    SynthHarness a, b;
    a.loadInit ();
    b.loadFactoryPreset ("Pluck");
    first.harness = &a;
    second.harness = &b;

    EXPECT_NE (a.getProcessor ().presetManager.getCurrentIndex (), b.getProcessor ().presetManager.getCurrentIndex ());
    a.setParameter ("cutoff", 500.0f);
    EXPECT_FLOAT_EQ (b.getParameter ("cutoff"), soloSecond.getParameter ("cutoff"));
    a.setParameter ("cutoff", soloFirst.getParameter ("cutoff"));

    renderInterleaved ({&first, &second}, numSamples, 256);

    EXPECT_LE (maxDifference (first.output, expectedFirst), 1.0e-6f);
    EXPECT_LE (maxDifference (second.output, expectedSecond), 1.0e-6f);

    // A note on one instance never sounds on the other.
    EXPECT_EQ (juzi::test::peak (juzi::test::view (second.output, sampleRate, 0.0, 2900.0 / sampleRate)), 0.0f);
}
