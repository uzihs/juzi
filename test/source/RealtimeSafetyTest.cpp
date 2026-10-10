#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AllocationCounter.h"
#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

// The audio callback must not allocate or free memory: on a real-time thread that can block on
// a lock inside the allocator and cause dropouts. Performance is checked with a generous margin.

namespace
{
using namespace juzi::test;

constexpr double sampleRate = 48000.0;
constexpr int maxBlockSize = 512;

// Keeps the optimiser from removing the allocations made by the counter's own test.
void* volatile escapedPointer = nullptr;

// Uses every part of the voice: both oscillators, noise, a modulated filter and both LFOs.
void loadHeavyPatch (SynthHarness& harness)
{
    harness.loadInit();
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Saw));
    harness.setChoice ("oscShape2", static_cast<int> (juzi::WaveShape::Square));
    harness.setParameter ("oscLevel2", 0.5f);
    harness.setParameter ("noiseLevel", 0.2f);
    harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
    harness.setParameter ("cutoff", 1500.0f);
    harness.setParameter ("modADSR2ToFilter", 0.5f);
    harness.setParameter ("modLFO1ToFilter", 0.3f);
    harness.setParameter ("modLFO2ToVCA", 0.5f);
    harness.setParameter ("lfoRate1", 6.0f);
    harness.setParameter ("lfoRate2", 0.7f);
}

struct ScheduledEvent
{
    int samplePosition = 0;
    juce::MidiMessage message;
};

struct ScheduledChange
{
    int samplePosition = 0;
    juce::String parameterId;
    float plainValue = 0.0f;
};

// Two seconds of playing: chords, a melody, the sustain pedal, all-notes-off, pitch bend and
// controllers, plus a stream of parameter changes. It never needs more than the 8 voices:
// stealing a voice allocates (see KnownIssues).
struct Session
{
    std::vector<ScheduledEvent> events;
    std::vector<ScheduledChange> changes;
    int numSamples = 0;
};

int toSamples (double seconds)
{
    return juce::roundToInt (seconds * sampleRate);
}

Session createSession()
{
    Session session;
    session.numSamples = toSamples (2.0);

    auto add = [&session] (double seconds, const juce::MidiMessage& message)
    {
        session.events.push_back ({ toSamples (seconds), message });
    };

    const int chord[] { 48, 55, 60, 64 };
    const int melody[] { 67, 69, 71, 72, 74 };

    for (const auto start : { 0.0, 1.1 })
        for (const auto note : chord)
            add (start, juce::MidiMessage::noteOn (1, note, 0.6f));

    int melodyNote = -1;

    for (int step = 1; step <= 19; ++step)
    {
        const auto time = 0.1 * static_cast<double> (step);

        if (melodyNote >= 0)
            add (time, juce::MidiMessage::noteOff (1, melodyNote));

        melodyNote = (step == 10 || step == 19) ? -1 : melody[step % 5];

        if (melodyNote >= 0)
            add (time + 0.001, juce::MidiMessage::noteOn (1, melodyNote, 0.7f));
    }

    add (0.30, juce::MidiMessage::aftertouchChange (1, 60, 90));
    add (0.35, juce::MidiMessage::channelPressureChange (1, 70));
    add (0.40, juce::MidiMessage::programChange (1, 3));
    const juce::uint8 sysEx[] { 0x7e, 0x7f, 0x06, 0x01 };
    add (0.45, juce::MidiMessage::createSysExMessage (sysEx, static_cast<int> (sizeof (sysEx))));
    add (0.55, juce::MidiMessage::controllerEvent (1, 64, 127));
    add (0.73, juce::MidiMessage::controllerEvent (1, 64, 0));
    add (1.00, juce::MidiMessage::allNotesOff (1));

    for (const auto note : chord)
        add (1.9, juce::MidiMessage::noteOff (1, note));

    for (int i = 0; i < 200; ++i)
    {
        const auto time = 0.01 * static_cast<double> (i) + 0.005;
        add (time, juce::MidiMessage::controllerEvent (1, 1, (i * 7) % 128));
        add (time, juce::MidiMessage::pitchWheel (1, (i * 997) % 16384));
    }

    std::stable_sort (session.events.begin(), session.events.end(),
                      [] (const auto& a, const auto& b) { return a.samplePosition < b.samplePosition; });

    const std::vector<std::pair<juce::String, float>> automation {
        { "cutoff", 300.0f }, { "filterType", 2.0f }, { "oscShape1", 3.0f }, { "lfoRate1", 15.0f },
        { "cutoff", 8000.0f }, { "filterType", 3.0f }, { "oscLevel2", 0.9f }, { "noiseLevel", 0.0f },
        { "lfoShape2", 2.0f }, { "outputVolume", 0.5f }, { "modLFO1ToVCA", -0.5f }, { "attack1", 0.3f },
        { "sustain1", 0.5f }, { "decay2", 1.0f }, { "filterType", 0.0f }, { "filterType", 1.0f },
        { "cutoff", 20000.0f }, { "cutoff", 20.0f }, { "oscShape2", 0.0f }, { "lfoDepth1", 1.0f },
    };

    for (int i = 0; i < 40; ++i)
    {
        const auto& [id, value] = automation[static_cast<size_t> (i) % automation.size()];
        session.changes.push_back ({ toSamples (0.05 * static_cast<double> (i)), id, value });
    }

    return session;
}

struct SessionResult
{
    std::size_t allocations = 0;
    std::size_t deallocations = 0;
    int firstBlockThatAllocated = -1;
    bool finite = true;
};

// Plays the session like a host: parameter changes and MIDI are prepared outside the callback,
// and only processBlock() is observed by the allocation counter.
SessionResult play (SynthHarness& harness, const Session& session, const std::vector<int>& blockSizes)
{
    harness.setParameter ("release1", 0.05f);
    harness.setParameter ("release2", 0.05f);

    auto& processor = harness.getProcessor();
    juce::AudioBuffer<float> buffer (2, maxBlockSize);
    juce::MidiBuffer midi;
    midi.ensureSize (8192);

    SessionResult result;
    std::size_t nextEvent = 0;
    std::size_t nextChange = 0;
    int blockIndex = 0;

    for (int start = 0; start < session.numSamples; ++blockIndex)
    {
        const auto numSamples = std::min (blockSizes[static_cast<size_t> (blockIndex) % blockSizes.size()],
                                          session.numSamples - start);

        for (; nextChange < session.changes.size() && session.changes[nextChange].samplePosition < start + numSamples; ++nextChange)
            harness.setParameter (session.changes[nextChange].parameterId, session.changes[nextChange].plainValue);

        midi.clear();

        for (; nextEvent < session.events.size() && session.events[nextEvent].samplePosition < start + numSamples; ++nextEvent)
            midi.addEvent (session.events[nextEvent].message, session.events[nextEvent].samplePosition - start);

        buffer.setSize (2, numSamples, false, false, true);

        {
            const ScopedAllocationCounter counter;
            processor.processBlock (buffer, midi);

            const auto allocations = counter.getNumAllocations();
            const auto deallocations = counter.getNumDeallocations();

            if ((allocations > 0 || deallocations > 0) && result.firstBlockThatAllocated < 0)
                result.firstBlockThatAllocated = blockIndex;

            result.allocations += allocations;
            result.deallocations += deallocations;
        }

        result.finite = result.finite && allFinite (buffer);
        start += numSamples;
    }

    return result;
}

void expectNoAllocations (SynthHarness& harness, const std::vector<int>& blockSizes)
{
    if (! ScopedAllocationCounter::isSupported())
        GTEST_SKIP() << "allocation counting is not available in sanitizer builds";

    const auto session = createSession();

    // Warm-up: lets JUCE grow internal containers to their working size once.
    loadHeavyPatch (harness);
    ASSERT_TRUE (play (harness, session, blockSizes).finite);

    loadHeavyPatch (harness);
    const auto result = play (harness, session, blockSizes);

    EXPECT_TRUE (result.finite);
    EXPECT_EQ (result.allocations, 0u) << "first in block " << result.firstBlockThatAllocated;
    EXPECT_EQ (result.deallocations, 0u) << "first in block " << result.firstBlockThatAllocated;
}
} // namespace

TEST (RealtimeSafety, TheAllocationCounterSeesAllocations)
{
    if (! ScopedAllocationCounter::isSupported())
        GTEST_SKIP() << "allocation counting is not available in sanitizer builds";

    {
        const ScopedAllocationCounter counter;

        {
            auto value = std::make_unique<int> (42);
            std::vector<float> samples (1000, 0.0f);
            escapedPointer = value.get();
            escapedPointer = samples.data();
        }

        EXPECT_EQ (counter.getNumAllocations(), 2u);
        EXPECT_EQ (counter.getNumDeallocations(), 2u);
    }

    if (ScopedAllocationCounter::countsMallocFamily())
    {
        {
            const ScopedAllocationCounter counter;
            juce::AudioBuffer<float> buffer (2, 1024);
            escapedPointer = buffer.getWritePointer (0);
            EXPECT_GE (counter.getNumAllocations(), 1u) << "AudioBuffer storage must be observed";
        }

        const ScopedAllocationCounter counter;
        juce::HeapBlock<float> samples (1024);
        juce::HeapBlock<float> block (256);
        escapedPointer = samples.get();
        escapedPointer = block.get();
        EXPECT_EQ (counter.getNumAllocations(), 2u) << "JUCE HeapBlocks allocate with malloc";
    }

    {
        const ScopedAllocationCounter counter;
        std::array<float, 64> onTheStack {};
        onTheStack[1] = 1.0f;
        EXPECT_EQ (onTheStack[1] + onTheStack[2], 1.0f);
        EXPECT_EQ (counter.getNumAllocations(), 0u);
    }

    escapedPointer = nullptr;
}

TEST (RealtimeSafety, NoAllocationWithNotesControllersAndParameterChanges)
{
    SynthHarness harness (sampleRate, maxBlockSize);
    expectNoAllocations (harness, { maxBlockSize });
}

TEST (RealtimeSafety, NoAllocationWithTheEditorAttached)
{
    // The editor's oscilloscope and LFO displays are fed from the audio callback.
    SynthHarness harness (sampleRate, maxBlockSize);
    const std::unique_ptr<juce::AudioProcessorEditor> editor (harness.getProcessor().createEditorAndMakeActive());
    ASSERT_NE (editor, nullptr);
    ASSERT_NE (harness.getProcessor().oscVisualiser.load(), nullptr);

    expectNoAllocations (harness, { maxBlockSize });
}

TEST (RealtimeSafety, NoAllocationWithVaryingBlockSizes)
{
    SynthHarness harness (sampleRate, maxBlockSize);
    expectNoAllocations (harness, { 512, 1, 17, 256, 333, 64, 500, 128, 2, 511 });
}

TEST (RealtimeSafety, EightVoicesOfAHeavyPatchRenderFasterThanRealTime)
{
    // A smoke test against gross slowdowns, not a benchmark: Debug builds on a busy CI machine
    // must pass comfortably.
    constexpr double seconds = 2.0;
    constexpr double minimumRealTimeFactor = 2.0;

    std::vector<TimedMidi> chord;

    for (const auto note : { 36, 43, 48, 55, 60, 64, 67, 72 })
        chord.push_back (noteOn (0.0, note, 0.8f));

    auto fastest = std::numeric_limits<double>::max();

    for (int run = 0; run < 3; ++run)
    {
        SynthHarness harness (sampleRate, maxBlockSize);
        loadHeavyPatch (harness);

        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto output = harness.render (seconds, chord);
        fastest = std::min (fastest, (juce::Time::getMillisecondCounterHiRes() - start) * 0.001);

        ASSERT_TRUE (allFinite (output));
    }

    const auto realTimeFactor = seconds / fastest;
    RecordProperty ("realTimeFactor", juce::String (realTimeFactor, 1).toStdString());
    EXPECT_GT (realTimeFactor, minimumRealTimeFactor);
}
