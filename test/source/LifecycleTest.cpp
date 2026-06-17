#include <gtest/gtest.h>
#include <juzi/juzi.h>
#include <array>

#include "TestHelpers.h"

using juzi::test::bufferHasDenormal;
using juzi::test::bufferIsFinite;
using juzi::test::bufferMaxMagnitude;

namespace
{

// JUCE plugin objects expect the GUI/message subsystem to be initialised. This
// global environment sets it up once for the whole test run, avoiding leaked
// singletons and message-thread assertions.
class JuceEnvironment : public ::testing::Environment
{
public:
    void SetUp() override    { initialiser = std::make_unique<juce::ScopedJuceInitialiser_GUI>(); }
    void TearDown() override { initialiser.reset(); }

private:
    std::unique_ptr<juce::ScopedJuceInitialiser_GUI> initialiser;
};

const auto* juceEnvironment = ::testing::AddGlobalTestEnvironment (new JuceEnvironment());

constexpr std::array<double, 3> sampleRates { 44100.0, 48000.0, 96000.0 };
constexpr std::array<int, 6>    blockSizes  { 32, 64, 128, 512, 1024, 511 };

// Maximum absolute value we ever expect on the output bus. The synth sums two
// oscillators plus noise and scales by velocity/envelope/output-volume, so a
// generous bound of 2.0 catches runaway/unstable output without false positives.
constexpr float outputBound = 2.0f;

juce::MidiBuffer makeNoteOn (int noteNumber = 60, float velocity = 0.8f)
{
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, noteNumber, velocity), 0);
    return midi;
}

juce::MidiBuffer makeNoteOff (int noteNumber = 60)
{
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOff (1, noteNumber), 0);
    return midi;
}

} // namespace

// prepareToPlay / processBlock / releaseResources must stay finite and bounded
// across the full matrix of supported sample rates and block sizes.
TEST (LifecycleTest, ProcessBlockAcrossSampleRatesAndBlockSizes)
{
    for (auto sampleRate : sampleRates)
    {
        for (auto blockSize : blockSizes)
        {
            juzi::PluginProcessor processor;
            processor.prepareToPlay (sampleRate, blockSize);

            juce::AudioBuffer<float> buffer (processor.getTotalNumOutputChannels(), blockSize);

            auto noteOn = makeNoteOn();
            processor.processBlock (buffer, noteOn);

            EXPECT_TRUE (bufferIsFinite (buffer))
                << "Non-finite output at " << sampleRate << " Hz, block " << blockSize;
            EXPECT_LE (bufferMaxMagnitude (buffer), outputBound)
                << "Output exceeded bounds at " << sampleRate << " Hz, block " << blockSize;

            // Several silent blocks afterwards should also remain well-behaved.
            for (int i = 0; i < 4; ++i)
            {
                juce::MidiBuffer empty;
                processor.processBlock (buffer, empty);
                EXPECT_TRUE (bufferIsFinite (buffer));
                EXPECT_LE (bufferMaxMagnitude (buffer), outputBound);
            }

            processor.releaseResources();
        }
    }
}

// Calling processBlock before prepareToPlay must not crash and must stay finite.
// Hosts always call prepareToPlay first, so this guards only against accidental
// misuse: an un-prepared processor should silently produce a clean buffer.
TEST (LifecycleTest, ProcessBlockBeforePrepareDoesNotCrash)
{
    juzi::PluginProcessor processor;

    juce::AudioBuffer<float> buffer (processor.getTotalNumOutputChannels(), 512);

    juce::MidiBuffer empty;
    EXPECT_NO_THROW (processor.processBlock (buffer, empty));
    EXPECT_TRUE (bufferIsFinite (buffer));
}

// Degenerate buffer sizes (empty and single-sample) must be handled gracefully.
TEST (LifecycleTest, EmptyAndSingleSampleBuffers)
{
    juzi::PluginProcessor processor;
    processor.prepareToPlay (48000.0, 512);

    const auto numChannels = processor.getTotalNumOutputChannels();

    {
        juce::AudioBuffer<float> emptyBuffer (numChannels, 0);
        auto noteOn = makeNoteOn();
        EXPECT_NO_THROW (processor.processBlock (emptyBuffer, noteOn));
        EXPECT_TRUE (bufferIsFinite (emptyBuffer));
    }

    {
        juce::AudioBuffer<float> singleSample (numChannels, 1);
        auto noteOn = makeNoteOn();
        EXPECT_NO_THROW (processor.processBlock (singleSample, noteOn));
        EXPECT_TRUE (bufferIsFinite (singleSample));
        EXPECT_LE (bufferMaxMagnitude (singleSample), outputBound);
    }

    processor.releaseResources();
}

// A note-on must never produce NaN/Inf, and output must stay within bounds while
// the note sustains.
TEST (LifecycleTest, NoteOnProducesFiniteBoundedOutput)
{
    juzi::PluginProcessor processor;
    constexpr int blockSize = 512;
    processor.prepareToPlay (48000.0, blockSize);

    juce::AudioBuffer<float> buffer (processor.getTotalNumOutputChannels(), blockSize);

    auto noteOn = makeNoteOn();
    processor.processBlock (buffer, noteOn);

    float observedMagnitude = bufferMaxMagnitude (buffer);

    for (int i = 0; i < 50; ++i)
    {
        juce::MidiBuffer empty;
        processor.processBlock (buffer, empty);
        EXPECT_TRUE (bufferIsFinite (buffer)) << "Non-finite output on block " << i;
        EXPECT_LE (bufferMaxMagnitude (buffer), outputBound);
        observedMagnitude = juce::jmax (observedMagnitude, bufferMaxMagnitude (buffer));
    }

    // Sanity check that the note actually produced sound.
    EXPECT_GT (observedMagnitude, 0.0f);

    processor.releaseResources();
}

// After a note-off and a long tail, the output must decay without leaking
// denormals (which would otherwise spike CPU on the audio thread).
TEST (LifecycleTest, NoDenormalLeakAfterNoteOffTail)
{
    juzi::PluginProcessor processor;
    constexpr int blockSize = 512;
    processor.prepareToPlay (48000.0, blockSize);

    juce::AudioBuffer<float> buffer (processor.getTotalNumOutputChannels(), blockSize);

    auto noteOn = makeNoteOn();
    processor.processBlock (buffer, noteOn);

    // Let the note sustain briefly.
    for (int i = 0; i < 4; ++i)
    {
        juce::MidiBuffer empty;
        processor.processBlock (buffer, empty);
    }

    auto noteOff = makeNoteOff();
    processor.processBlock (buffer, noteOff);

    // Process well beyond the longest release time to flush the tail.
    for (int i = 0; i < 200; ++i)
    {
        juce::MidiBuffer empty;
        processor.processBlock (buffer, empty);
        EXPECT_TRUE (bufferIsFinite (buffer));
        EXPECT_FALSE (bufferHasDenormal (buffer)) << "Denormal leak on tail block " << i;
    }

    processor.releaseResources();
}
