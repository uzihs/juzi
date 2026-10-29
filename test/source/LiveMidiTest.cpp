// Live MIDI tests: the play_midi tool (Tools/play_midi) plays ABC tunes into a virtual MIDI
// port, and Juzi, hosted the way the standalone app hosts it, receives and plays them. They
// cover the path the offline tests skip: the operating system's MIDI service, juce::MidiInput,
// AudioProcessorPlayer's timestamping, and real-time block scheduling.
//
// They need a machine that can create virtual MIDI ports (macOS, or Linux with the ALSA
// sequencer) and the play_midi binary in JUZI_PLAY_MIDI. Without either they skip, unless
// JUZI_TEST_REQUIRE_MIDI=1, as in the "Live MIDI" CI job, makes that a failure.

#include "helpers/AudioAnalysis.h"
#include "helpers/LiveMidiHost.h"
#include "helpers/PlayMidiProcess.h"
#include "helpers/SynthHarness.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <regex>
#include <unistd.h>
#include <string>
#include <utility>
#include <vector>

namespace juzi::test
{
namespace
{

constexpr int portTimeoutMs = 5000;
constexpr float silence = 1.0e-4f;

// One note event as play_midi printed it: when it was sent (or, with --dry-run, scheduled).
struct PlayedEvent
{
    double timeSeconds = 0.0;
    bool noteOn = false;
    int note = 0;
    int velocity = 0;
};

// Parses lines like "[   0.500s] NOTE ON  E4   (note 64, velocity 90)".
std::vector<PlayedEvent> parsePlayedEvents (const juce::String& output)
{
    static const std::regex pattern (R"(^\[\s*([0-9.]+)s\] NOTE (ON|OFF)\s+\S+\s+\(note (\d+)(?:, velocity (\d+))?\))");
    std::vector<PlayedEvent> events;
    juce::StringArray lines;
    lines.addLines (output);
    for (const auto& line : lines)
    {
        std::smatch match;
        const auto text = line.toStdString ();
        if (!std::regex_search (text, match, pattern))
            continue;
        const bool on = match[2] == "ON";
        events.push_back ({std::stod (match[1]), on, std::stoi (match[3]), on ? std::stoi (match[4]) : 0});
    }
    return events;
}

PlayedEvent toPlayedEvent (const ReceivedMidi& received)
{
    const auto& m = received.message;
    return {received.timeSeconds, m.isNoteOn (), m.getNoteNumber (), m.isNoteOn () ? m.getVelocity () : 0};
}

std::vector<ReceivedMidi> noteEvents (const std::vector<ReceivedMidi>& received)
{
    std::vector<ReceivedMidi> notes;
    for (const auto& r : received)
        if (r.message.isNoteOnOrOff ())
            notes.push_back (r);
    return notes;
}

juce::File fixture (const char* name)
{
    return juce::File (JUZI_TEST_SOURCE_DIR).getChildFile ("midi").getChildFile (name);
}

double median (std::vector<double> values)
{
    const auto middle = values.begin () + static_cast<std::ptrdiff_t> (values.size () / 2);
    std::nth_element (values.begin (), middle, values.end ());
    return *middle;
}

double noteFrequency (int note)
{
    return 440.0 * std::pow (2.0, (note - 69) / 12.0);
}

::testing::AssertionResult sameNotes (const std::vector<PlayedEvent>& expected, const std::vector<PlayedEvent>& actual)
{
    if (expected.size () != actual.size ())
        return ::testing::AssertionFailure ()
               << "expected " << expected.size () << " note events, got " << actual.size ();
    for (size_t i = 0; i < expected.size (); ++i)
    {
        const auto& e = expected[i];
        const auto& a = actual[i];
        if (e.noteOn != a.noteOn || e.note != a.note || e.velocity != a.velocity)
            return ::testing::AssertionFailure ()
                   << "event " << i << ": expected " << (e.noteOn ? "on " : "off ") << e.note << " velocity "
                   << e.velocity << ", got " << (a.noteOn ? "on " : "off ") << a.note << " velocity " << a.velocity;
    }
    return ::testing::AssertionSuccess ();
}

class LiveMidi : public ::testing::Test
{
protected:
    void SetUp () override
    {
        const bool required = juce::SystemStats::getEnvironmentVariable ("JUZI_TEST_REQUIRE_MIDI", {}) == "1";
        const char* missing = nullptr;
        if (!midiSystemAvailable ())
            missing = "this machine can't create virtual MIDI ports (no CoreMIDI or /dev/snd/seq)";
        else if (!PlayMidiProcess::findExecutable ().existsAsFile ())
            missing = "JUZI_PLAY_MIDI does not name the play_midi binary (cargo build in Tools/play_midi)";

        if (missing != nullptr)
        {
            if (required)
                FAIL () << missing;
            GTEST_SKIP () << missing;
        }

        harness.loadInit ();
        harness.setParameter ("release1", 0.05f); // short tails keep notes apart
    }

    void TearDown () override { host.close (); }

    // Starts play_midi with these arguments on a port of its own, connects Juzi to it, and
    // only then lets it play, so the first note can't be missed.
    void play (juce::StringArray arguments)
    {
        static int runs = 0;
        portName = "juzi-test-" + juce::String (static_cast<int> (getpid ())) + "-" + juce::String (++runs);
        arguments.addArray ({"--wait", "--port-name", portName});

        ASSERT_TRUE (player.start (PlayMidiProcess::findExecutable (), arguments)) << player.getError ();
        ASSERT_TRUE (player.waitForLine ("ready", portTimeoutMs)) << player.getOutput ();
        ASSERT_TRUE (host.open (portName, portTimeoutMs)) << "no MIDI input named " << portName;
        player.startPlayback ();
    }

    // Plays a whole tune and waits for play_midi to finish and the release tail to die away.
    void playToEnd (juce::StringArray arguments, double tuneSeconds)
    {
        ASSERT_NO_FATAL_FAILURE (play (std::move (arguments)));
        const int timeoutMs = static_cast<int> ((tuneSeconds + 5.0) * 1000.0);
        int exitCode = -1;
        while (player.isRunning () && exitCode == -1)
        {
            LiveMidiHost::waitFor (0.05);
            exitCode = player.waitForExit (0);
            ASSERT_LT (host.secondsSinceOpen () * 1000.0, timeoutMs) << player.getOutput ();
        }
        ASSERT_EQ (exitCode, 0) << player.getOutput ();
        LiveMidiHost::waitFor (0.3);
    }

    // The events play_midi schedules for these arguments, from --dry-run.
    static std::vector<PlayedEvent> scheduledEvents (juce::StringArray arguments)
    {
        PlayMidiProcess dryRun;
        arguments.add ("--dry-run");
        EXPECT_TRUE (dryRun.start (PlayMidiProcess::findExecutable (), arguments)) << dryRun.getError ();
        EXPECT_EQ (dryRun.waitForExit (portTimeoutMs), 0) << dryRun.getOutput ();
        return parsePlayedEvents (dryRun.getOutput ());
    }

    std::vector<PlayedEvent> receivedNoteEvents () const
    {
        std::vector<PlayedEvent> events;
        for (const auto& r : noteEvents (host.getReceivedMidi ()))
            events.push_back (toPlayedEvent (r));
        return events;
    }

    SynthHarness harness;
    LiveMidiHost host{harness};
    PlayMidiProcess player;
    juce::String portName;
};

TEST_F (LiveMidi, PortIsFoundAndOpened)
{
    ASSERT_NO_FATAL_FAILURE (play ({"-n", "C"}));
    EXPECT_TRUE (host.getOpenedDeviceName ().contains (portName)) << host.getOpenedDeviceName ();
}

TEST_F (LiveMidi, ReceivesTheTuneExactly)
{
    const juce::StringArray tune{fixture ("scale.abc").getFullPathName ()};
    const auto expected = scheduledEvents (tune);
    ASSERT_EQ (expected.size (), 16u);

    ASSERT_NO_FATAL_FAILURE (playToEnd (tune, 4.0));

    // Every note, in order, with play_midi's velocities (p = 60, f = 105), on channel 1, and
    // exactly what play_midi says it sent.
    EXPECT_TRUE (sameNotes (expected, receivedNoteEvents ()));
    EXPECT_TRUE (sameNotes (expected, parsePlayedEvents (player.getOutput ())));
    for (const auto& r : noteEvents (host.getReceivedMidi ()))
        EXPECT_EQ (r.message.getChannel (), 1);
}

TEST_F (LiveMidi, KeepsTheTuneTiming)
{
    const juce::StringArray tune{fixture ("scale.abc").getFullPathName ()};
    ASSERT_NO_FATAL_FAILURE (playToEnd (tune, 4.0));

    const auto sent = parsePlayedEvents (player.getOutput ());
    const auto received = noteEvents (host.getReceivedMidi ());
    ASSERT_EQ (sent.size (), received.size ());
    ASSERT_FALSE (sent.empty ());

    // Delivery delay, compared with the typical one: a busy CI machine may send late, so
    // compare with what play_midi says it sent, not with the score.
    std::vector<double> delays;
    for (size_t i = 0; i < sent.size (); ++i)
        delays.push_back (received[i].timeSeconds - sent[i].timeSeconds);
    const double typicalDelay = median (delays);
    for (size_t i = 0; i < sent.size (); ++i)
        EXPECT_NEAR (delays[i], typicalDelay, 0.03) << "event " << i;

    // The tune still takes about as long as the score says (eight beats at 120 BPM).
    EXPECT_NEAR (received.back ().timeSeconds - received.front ().timeSeconds, 4.0, 0.25);

    // And the processor heard each message in the block that followed its arrival.
    for (size_t i = 1; i < received.size (); ++i)
        EXPECT_GE (received[i].sampleIndex, received[i - 1].sampleIndex);
    const int lastSample = received.back ().sampleIndex;
    EXPECT_NEAR (lastSample - received.front ().sampleIndex, 4.0 * host.getSampleRate (), 0.25 * host.getSampleRate ());
}

TEST_F (LiveMidi, ShowsHeldNotesOnTheKeyboard)
{
    ASSERT_NO_FATAL_FAILURE (playToEnd ({fixture ("chord.abc").getFullPathName ()}, 1.5));

    LiveMidiHost::HeldKeys chord;
    for (const int note : {60, 64, 67})
        chord.set (static_cast<size_t> (note));

    int chordBlocks = 0;
    for (const auto& held : host.getHeldKeysPerBlock ())
        if (held == chord)
            ++chordBlocks;

    // The triad lasts one second: most of that time all three keys, and only they, are lit.
    const double chordSeconds = chordBlocks * host.getBlockSize () / host.getSampleRate ();
    EXPECT_GT (chordSeconds, 0.8);
    EXPECT_LT (chordSeconds, 1.2);
    EXPECT_TRUE (host.getHeldKeys ().none ());
}

TEST_F (LiveMidi, PlaysTheRightPitches)
{
    ASSERT_NO_FATAL_FAILURE (playToEnd ({fixture ("scale.abc").getFullPathName ()}, 4.0));

    const auto audio = host.getAudio ();
    ASSERT_TRUE (allFinite (audio));
    EXPECT_LT (peak (audio), 1.0f);

    int checked = 0;
    for (const auto& r : noteEvents (host.getReceivedMidi ()))
    {
        if (!r.message.isNoteOn ())
            continue;
        const int note = r.message.getNoteNumber ();
        SCOPED_TRACE ("note " + juce::String (note));

        // The middle of each half-second note, clear of the attack and the release.
        const double start = r.sampleIndex / host.getSampleRate ();
        const auto window = view (audio, host.getSampleRate (), start + 0.1, start + 0.4);
        ASSERT_GT (window.numSamples, 0);
        EXPECT_GT (rms (window), 0.01);
        EXPECT_NEAR (centsBetween (zeroCrossingFrequency (window, host.getSampleRate ()), noteFrequency (note)), 0.0,
                     5.0);
        ++checked;
    }
    EXPECT_EQ (checked, 8);
}

TEST_F (LiveMidi, RetriggersRepeatedNotes)
{
    ASSERT_NO_FATAL_FAILURE (playToEnd ({fixture ("repeated.abc").getFullPathName ()}, 2.0));

    // play_midi releases a repeated pitch before striking it again, so A4 alternates off and on.
    const auto received = noteEvents (host.getReceivedMidi ());
    ASSERT_EQ (received.size (), 8u);
    for (size_t i = 0; i < received.size (); ++i)
    {
        EXPECT_EQ (received[i].message.getNoteNumber (), 69);
        EXPECT_EQ (received[i].message.isNoteOn (), i % 2 == 0) << "event " << i;
    }

    // Each strike sounds, at A4.
    const auto audio = host.getAudio ();
    for (size_t i = 0; i < received.size (); i += 2)
    {
        SCOPED_TRACE ("strike " + juce::String (static_cast<int> (i / 2 + 1)));
        const double start = received[i].sampleIndex / host.getSampleRate ();
        const auto window = view (audio, host.getSampleRate (), start + 0.1, start + 0.4);
        EXPECT_GT (rms (window), 0.01);
        EXPECT_NEAR (centsBetween (zeroCrossingFrequency (window, host.getSampleRate ()), 440.0), 0.0, 5.0);
    }
}

TEST_F (LiveMidi, EndsInSilence)
{
    ASSERT_NO_FATAL_FAILURE (playToEnd ({fixture ("scale.abc").getFullPathName ()}, 4.0));

    const auto audio = host.getAudio ();
    const double end = audio.getNumSamples () / host.getSampleRate ();
    EXPECT_LT (peak (view (audio, host.getSampleRate (), end - 0.2, end)), silence);
    EXPECT_TRUE (host.getHeldKeys ().none ());
}

TEST_F (LiveMidi, CtrlCReleasesTheNote)
{
    // A note far longer than the test: only Ctrl+C can end it.
    ASSERT_NO_FATAL_FAILURE (play ({"-n", "[L:1/1] A8"}));
    ASSERT_TRUE (host.waitForMidi (1, portTimeoutMs));
    LiveMidiHost::waitFor (0.3);
    ASSERT_TRUE (host.getHeldKeys ().test (69));

    const double interruptedAt = host.secondsSinceOpen ();
    player.interrupt ();
    EXPECT_EQ (player.waitForExit (portTimeoutMs), 0) << player.getOutput ();
    LiveMidiHost::waitFor (0.3);

    const auto received = noteEvents (host.getReceivedMidi ());
    ASSERT_EQ (received.size (), 2u);
    EXPECT_TRUE (received[1].message.isNoteOff ());
    EXPECT_EQ (received[1].message.getNoteNumber (), 69);
    EXPECT_LT (received[1].timeSeconds - interruptedAt, 0.1);
    EXPECT_TRUE (host.getHeldKeys ().none ());

    const auto audio = host.getAudio ();
    const double end = audio.getNumSamples () / host.getSampleRate ();
    EXPECT_LT (peak (view (audio, host.getSampleRate (), end - 0.1, end)), silence);
}

TEST_F (LiveMidi, LoopRepeatsTheTune)
{
    // One second per pass: C then E.
    ASSERT_NO_FATAL_FAILURE (play ({"--loop", "-n", "[L:1/4] C E"}));
    ASSERT_TRUE (host.waitForMidi (12, 10000)) << player.getOutput ();
    player.interrupt ();
    EXPECT_EQ (player.waitForExit (portTimeoutMs), 0) << player.getOutput ();
    LiveMidiHost::waitFor (0.3);

    const auto received = noteEvents (host.getReceivedMidi ());
    ASSERT_GE (received.size (), 12u);
    const std::vector<std::pair<bool, int>> pass{{true, 60}, {false, 60}, {true, 64}, {false, 64}};
    for (size_t i = 0; i < 12; ++i)
    {
        EXPECT_EQ (received[i].message.isNoteOn (), pass[i % 4].first) << "event " << i;
        EXPECT_EQ (received[i].message.getNoteNumber (), pass[i % 4].second) << "event " << i;
    }

    // Each event arrives in step with play_midi's send time, and the passes follow the score
    // (C at 0 s, E at 0.5 s, every second). A busy CI machine can deliver or send any one event
    // late by ~0.1 s, so both are measured from the median offset.
    const auto sent = parsePlayedEvents (player.getOutput ());
    ASSERT_GE (sent.size (), 12u) << player.getOutput ();
    std::vector<double> delays;
    std::vector<double> lateness;
    for (size_t i = 0; i < 12; ++i)
    {
        const double scheduled = static_cast<double> (i / 4) + (i % 4 == 0 ? 0.0 : i % 4 == 3 ? 1.0 : 0.5);
        delays.push_back (received[i].timeSeconds - sent[i].timeSeconds);
        lateness.push_back (received[i].timeSeconds - scheduled);
    }
    const double typicalDelay = median (delays);
    const double typicalLateness = median (lateness);
    for (size_t i = 0; i < 12; ++i)
    {
        EXPECT_NEAR (delays[i], typicalDelay, 0.05) << "event " << i;
        EXPECT_NEAR (lateness[i], typicalLateness, 0.15) << "event " << i;
    }
    EXPECT_TRUE (host.getHeldKeys ().none ());
}

// Known issue: a MIDI source that disappears without sending note offs (here play_midi is
// killed outright) leaves its notes held for good, in the standalone app too. Juzi could
// release the notes of an input that goes away. Enable this test when it does.
TEST_F (LiveMidi, DISABLED_KilledSenderDoesNotLeaveNoteStuck)
{
    ASSERT_NO_FATAL_FAILURE (play ({"-n", "[L:1/1] A8"}));
    ASSERT_TRUE (host.waitForMidi (1, portTimeoutMs));
    LiveMidiHost::waitFor (0.3);

    player.kill ();
    player.waitForExit (portTimeoutMs);
    LiveMidiHost::waitFor (1.0);

    EXPECT_TRUE (host.getHeldKeys ().none ());
    const auto audio = host.getAudio ();
    const double end = audio.getNumSamples () / host.getSampleRate ();
    EXPECT_LT (peak (view (audio, host.getSampleRate (), end - 0.1, end)), silence);
}

} // namespace
} // namespace juzi::test
