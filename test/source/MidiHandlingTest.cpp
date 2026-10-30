#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

// How the processor reacts to MIDI: timing, channels, pedals, polyphony and voice stealing.

namespace
{
using namespace juzi::test;

constexpr double sampleRate = 48000.0;

// A square wave through an almost rectangular envelope at full volume: |output| is exactly
// velocity while a note is held, so note boundaries are visible to the sample.
void loadGatePatch (SynthHarness& harness)
{
    harness.loadInit ();
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Square));
    harness.setParameter ("attack1", 0.01f);
    harness.setParameter ("decay1", 0.01f);
    harness.setParameter ("sustain1", 1.0f);
    harness.setParameter ("release1", 0.01f);
    harness.setParameter ("release2", 0.01f);
    harness.setParameter ("outputVolume", 1.0f);
}

TimedMidi at (int samplePosition, const juce::MidiMessage& message)
{
    return {samplePosition / sampleRate, message};
}

bool identical (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumChannels () != b.getNumChannels () || a.getNumSamples () != b.getNumSamples ())
        return false;

    for (int channel = 0; channel < a.getNumChannels (); ++channel)
        for (int i = 0; i < a.getNumSamples (); ++i)
            if (std::abs (a.getSample (channel, i) - b.getSample (channel, i)) > 0.0f)
                return false;

    return true;
}

// MIDI velocities have 7 bits: the level a gate-patch note holds at for a given velocity.
float heldLevel (float velocity)
{
    return juce::MidiMessage::noteOn (1, 60, velocity).getFloatVelocity ();
}

// The smallest |sample| in a window: equals the held level for a gate-patch note.
float minAbs (SignalView signal)
{
    auto result = std::numeric_limits<float>::max ();

    for (int i = 0; i < signal.numSamples; ++i)
        result = std::min (result, std::abs (signal.data[i]));

    return result;
}

double noteHz (int note)
{
    return juce::MidiMessage::getMidiNoteInHertz (note);
}

double semitonesAbove (double frequencyHz, double semitones)
{
    return frequencyHz * std::exp2 (semitones / 12.0);
}

// The gate patch with the mod wheel routed half way to the VCA: the held level is
// 0.5 + 0.5 * wheel, so it reads the wheel position directly.
void loadModWheelPatch (SynthHarness& harness)
{
    loadGatePatch (harness);
    harness.setParameter ("modModWheelToVCA", 0.5f);
}

float wheelLevel (int controllerValue)
{
    return 0.5f + 0.5f * static_cast<float> (controllerValue) / 127.0f;
}
} // namespace

TEST (MidiHandling, NoteOnAndNoteOffAreSampleAccurate)
{
    constexpr float velocity = 0.75f;

    for (const auto onSample : {0, 1, 31, 255, 256, 1000, 4321})
    {
        SCOPED_TRACE (onSample);
        SynthHarness harness (sampleRate);
        loadGatePatch (harness);

        const auto offSample = onSample + 2000 + onSample % 7;
        const auto output = harness.render (0.2, {at (onSample, juce::MidiMessage::noteOn (1, 60, velocity)),
                                                  at (offSample, juce::MidiMessage::noteOff (1, 60))});
        const auto* left = output.getReadPointer (0);

        EXPECT_EQ (firstSampleAbove (view (output), 0.0f), onSample);
        EXPECT_EQ (std::abs (left[offSample - 1]), heldLevel (velocity)) << "not yet released";
        EXPECT_LT (std::abs (left[offSample]), heldLevel (velocity)) << "release starts at the note-off";
    }
}

TEST (MidiHandling, VelocityZeroActsAsNoteOff)
{
    SynthHarness noteOffHarness, velocityZeroHarness;
    loadGatePatch (noteOffHarness);
    loadGatePatch (velocityZeroHarness);

    const auto expected = noteOffHarness.render (0.5, {noteOn (0.0, 60, 0.8f), noteOff (0.25, 60)});
    const auto actual = velocityZeroHarness.render (
        0.5, {noteOn (0.0, 60, 0.8f), {0.25, juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (0))}});

    EXPECT_TRUE (identical (actual, expected));
    EXPECT_EQ (peak (view (actual, sampleRate, 0.3, 0.5)), 0.0f);
}

TEST (MidiHandling, NotesPlayOnAnyChannelButOnlyTheirOwnChannelReleasesThem)
{
    SynthHarness reference;
    loadGatePatch (reference);
    const auto expected = reference.render (0.5, {noteOn (0.0, 60, 0.8f), noteOff (0.25, 60)});

    for (const auto channel : {2, 10, 16})
    {
        SCOPED_TRACE (channel);

        SynthHarness sameChannel;
        loadGatePatch (sameChannel);
        EXPECT_TRUE (identical (
            sameChannel.render (0.5, {noteOn (0.0, 60, 0.8f, channel), noteOff (0.25, 60, channel)}), expected));

        SynthHarness otherChannel;
        loadGatePatch (otherChannel);
        const auto output = otherChannel.render (0.5, {noteOn (0.0, 60, 0.8f, channel), noteOff (0.25, 60, 1)});
        EXPECT_EQ (minAbs (view (output, sampleRate, 0.25, 0.5)), heldLevel (0.8f))
            << "released by a note-off on another channel";
    }
}

TEST (MidiHandling, SustainPedalHoldsReleasedNotesUntilLifted)
{
    SynthHarness harness;
    loadGatePatch (harness);

    const auto output = harness.render (1.0, {noteOn (0.0, 60, 0.8f), controller (0.1, 64, 127), noteOff (0.2, 60),
                                              controller (0.4, 64, 64), // 64 and above: still down
                                              controller (0.6, 64, 0)});

    EXPECT_EQ (minAbs (view (output, sampleRate, 0.05, 0.6)), heldLevel (0.8f))
        << "the pedal must hold the note at full level";
    EXPECT_EQ (peak (view (output, sampleRate, 0.62, 1.0)), 0.0f) << "lifting the pedal must release the note";

    SynthHarness pedalUp;
    loadGatePatch (pedalUp);
    const auto unsustained =
        pedalUp.render (0.5, {noteOn (0.0, 60, 0.8f), controller (0.1, 64, 63), noteOff (0.2, 60)});
    EXPECT_EQ (peak (view (unsustained, sampleRate, 0.22, 0.5)), 0.0f) << "values below 64 are pedal up";
}

TEST (MidiHandling, AllNotesOffAndAllSoundOffReleaseEveryNote)
{
    for (const auto controllerNumber : {120, 123})
    {
        SCOPED_TRACE (controllerNumber);
        SynthHarness harness;
        loadGatePatch (harness);

        const auto output =
            harness.render (1.0, {noteOn (0.0, 60, 0.25f), noteOn (0.0, 64, 0.25f), noteOn (0.0, 67, 0.25f),
                                  controller (0.3, controllerNumber, 0), noteOn (0.6, 72, 0.5f)});

        EXPECT_GT (rms (view (output, sampleRate, 0.1, 0.3)), 0.1);
        EXPECT_EQ (peak (view (output, sampleRate, 0.32, 0.6)), 0.0f) << "notes still sounding";
        EXPECT_EQ (minAbs (view (output, sampleRate, 0.62, 1.0)), heldLevel (0.5f)) << "new notes must play again";
    }
}

TEST (MidiHandling, EightVoicesMixLinearlyBelowTheLimiterCeiling)
{
    const std::vector<std::pair<int, float>> notes{{48, 0.9f}, {52, 0.3f}, {55, 0.5f}, {59, 0.7f},
                                                   {62, 0.4f}, {65, 1.0f}, {69, 0.6f}, {72, 0.8f}};

    std::vector<TimedMidi> chord;
    juce::AudioBuffer<float> sumOfSingleNotes;

    for (const auto& [note, velocity] : notes)
    {
        chord.push_back (noteOn (0.0, note, velocity));
        chord.push_back (noteOff (0.6, note));

        SynthHarness single;
        single.loadInit ();
        single.setParameter ("attack1", 0.0f);
        single.setParameter ("decay1", 0.0f);
        single.setParameter ("sustain1", 1.0f);
        single.setParameter ("outputVolume", -24.0f);
        const auto output = single.render (1.0, {noteOn (0.0, note, velocity), noteOff (0.6, note)});

        if (sumOfSingleNotes.getNumSamples () == 0)
            sumOfSingleNotes.makeCopyOf (output);
        else
            for (int channel = 0; channel < output.getNumChannels (); ++channel)
                sumOfSingleNotes.addFrom (channel, 0, output, channel, 0, output.getNumSamples ());
    }

    SynthHarness harness;
    harness.loadInit ();
    harness.setParameter ("attack1", 0.0f);
    harness.setParameter ("decay1", 0.0f);
    harness.setParameter ("sustain1", 1.0f);
    harness.setParameter ("outputVolume", -24.0f);
    const auto output = harness.render (1.0, chord);

    ASSERT_EQ (output.getNumSamples (), sumOfSingleNotes.getNumSamples ());
    float maxError = 0.0f;
    const auto actual = view (output, sampleRate, 0.2, 0.5);
    const auto expected = view (sumOfSingleNotes, sampleRate, 0.2, 0.5);

    for (int i = 0; i < actual.numSamples; ++i)
        maxError =
            std::max (maxError, std::abs (actual.data[i] - expected.data[i] / static_cast<float> (notes.size ())));

    EXPECT_LT (maxError, 1.0e-5f);
    EXPECT_LE (peak (output), 1.0f);
    EXPECT_LT (peak (output), 1.0f) << "the limiter should remain inactive below full scale";
}

TEST (MidiHandling, TheNinthNoteStealsTheQuietestUnprotectedVoiceWithoutAClick)
{
    // The lowest and highest held notes are protected; of the rest, the quietest is stolen.
    const std::vector<int> heldNotes{60, 62, 64, 65, 67, 69, 71, 72};
    constexpr int ninthNote = 74;
    constexpr int stolenNote = 69;
    constexpr auto velocity = 0.1f;

    std::vector<TimedMidi> events;

    for (size_t i = 0; i < heldNotes.size (); ++i)
        events.push_back (noteOn (0.05 * static_cast<double> (i), heldNotes[i], velocity));

    events.push_back (noteOn (0.5, ninthNote, velocity));

    SynthHarness harness;
    harness.loadInit ();
    const auto output = harness.render (1.5, events);

    ASSERT_TRUE (allFinite (output));
    EXPECT_LT (maxSecondDifference (view (output, sampleRate, 0.49, 0.51)), 0.1f)
        << "voice stealing should not introduce a click";
    const Spectrum spectrum (view (output, sampleRate, 0.7, 1.5), sampleRate);
    const auto heldLevel = spectrum.toneDb (noteHz (60));

    EXPECT_LT (spectrum.toneDb (noteHz (stolenNote)), heldLevel - 60.0)
        << "the quietest unprotected note should be gone";

    for (const auto note : heldNotes)
    {
        if (note == stolenNote)
            continue;

        EXPECT_NEAR (spectrum.toneDb (noteHz (note)), heldLevel, 0.5) << note;
    }

    EXPECT_NEAR (spectrum.toneDb (noteHz (ninthNote)), heldLevel, 0.5) << ninthNote;
}

TEST (MidiHandling, OnScreenKeyboardNotesAreInjected)
{
    SynthHarness keyboard, midi;
    loadGatePatch (keyboard);
    loadGatePatch (midi);

    keyboard.getProcessor ().keyboardState.noteOn (1, 60, 0.8f);
    const auto keyboardOn = keyboard.render (0.25);
    keyboard.getProcessor ().keyboardState.noteOff (1, 60, 0.0f);
    const auto keyboardOff = keyboard.render (0.25);

    const auto midiOn = midi.render (0.25, {noteOn (0.0, 60, 0.8f)});
    const auto midiOff = midi.render (0.25, {noteOff (0.0, 60)});

    EXPECT_GT (peak (keyboardOn), 0.0f);
    EXPECT_TRUE (identical (keyboardOn, midiOn));
    EXPECT_TRUE (identical (keyboardOff, midiOff));
}

TEST (MidiHandling, SystemAndUnassignedMessagesDoNotChangeTheSound)
{
    const std::vector<TimedMidi> note{noteOn (0.0, 60, 0.8f), noteOff (0.6, 60)};

    SynthHarness reference;
    reference.loadInit ();
    const auto expected = reference.render (1.0, note);

    const juce::uint8 sysExData[]{0x7e, 0x7f, 0x06, 0x01};
    auto events = note;
    events.push_back ({0.05, juce::MidiMessage::createSysExMessage (sysExData, static_cast<int> (sizeof (sysExData)))});
    events.push_back ({0.10, juce::MidiMessage::midiClock ()});
    events.push_back ({0.11, juce::MidiMessage::midiStart ()});
    events.push_back ({0.12, juce::MidiMessage::midiContinue ()});
    events.push_back ({0.13, juce::MidiMessage::midiStop ()});
    events.push_back ({0.14, juce::MidiMessage::songPositionPointer (16)});
    events.push_back ({0.15, juce::MidiMessage::quarterFrame (1, 2)});
    events.push_back ({0.16, juce::MidiMessage (0xfe)}); // active sensing
    events.push_back ({0.20, juce::MidiMessage::programChange (1, 5)});
    events.push_back (controller (0.25, 7, 10));   // channel volume
    events.push_back (controller (0.30, 10, 0));   // pan
    events.push_back (controller (0.35, 11, 20));  // expression
    events.push_back (controller (0.40, 91, 127)); // reverb send

    SynthHarness harness;
    harness.loadInit ();
    EXPECT_TRUE (identical (harness.render (1.0, events), expected));
}

TEST (MidiHandling, PerformanceControllersAreHarmless)
{
    // Pitch bend and the mod wheel change the sound, but must not break the note.
    SynthHarness reference;
    reference.loadInit ();
    const auto expected = reference.render (1.0, {noteOn (0.0, 60, 0.8f), noteOff (0.6, 60)});

    std::vector<TimedMidi> events{noteOn (0.0, 60, 0.8f), noteOff (0.6, 60)};

    for (int i = 0; i <= 10; ++i)
    {
        const auto time = 0.05 * static_cast<double> (i);
        events.push_back (pitchWheel (time, i % 2 == 0 ? 0 : 16383));
        events.push_back (controller (time + 0.01, 1, (i * 13) % 128));
        events.push_back ({time + 0.02, juce::MidiMessage::aftertouchChange (1, 60, (i * 29) % 128)});
        events.push_back ({time + 0.03, juce::MidiMessage::channelPressureChange (1, (i * 37) % 128)});
    }

    events.push_back (pitchWheel (0.55, 8192));

    SynthHarness harness;
    harness.loadInit ();
    const auto output = harness.render (1.0, events);

    ASSERT_TRUE (allFinite (output));
    EXPECT_FALSE (containsDenormals (output));
    EXPECT_LE (peak (output), peak (expected) * 1.01f);
    EXPECT_GT (rms (view (output, sampleRate, 0.1, 0.6)), 0.5 * rms (view (expected, sampleRate, 0.1, 0.6)));
    EXPECT_EQ (peak (view (output, sampleRate, 0.95, 1.0)), 0.0f) << "the note-off must still work";
}

TEST (MidiHandling, ManyEventsInOneBlockAreAllHandled)
{
    constexpr int blockSize = 512;
    SynthHarness harness (sampleRate, blockSize);
    harness.loadInit ();
    harness.setParameter ("release1", 0.05f);
    harness.setParameter ("release2", 0.05f);

    // 200 note-ons and note-offs in the first block, then one note that stays on.
    std::vector<TimedMidi> events;

    for (int i = 0; i < 100; ++i)
    {
        const auto note = 36 + i % 48;
        events.push_back (at (5 * i, juce::MidiMessage::noteOn (1, note, 0.5f)));
        events.push_back (at (5 * i + 2, juce::MidiMessage::noteOff (1, note)));
    }

    events.push_back (at (505, juce::MidiMessage::noteOn (1, 69, 0.8f)));
    const auto output = harness.render (1.0, events);

    SynthHarness reference (sampleRate, blockSize);
    reference.loadInit ();
    const auto single = reference.render (1.0, {at (505, juce::MidiMessage::noteOn (1, 69, 0.8f))});

    ASSERT_TRUE (allFinite (output));
    const auto remaining = view (output, sampleRate, 0.4, 1.0);
    EXPECT_NEAR (centsBetween (zeroCrossingFrequency (remaining, sampleRate), 440.0), 0.0, 1.0)
        << "only the held A4 should remain";
    EXPECT_NEAR (gainToDb (rms (remaining)), gainToDb (rms (view (single, sampleRate, 0.4, 1.0))), 0.05);
}

TEST (MidiHandling, ExtremeNotesPlayCleanly)
{
    for (const auto shape :
         {juzi::WaveShape::Sine, juzi::WaveShape::Saw, juzi::WaveShape::Square, juzi::WaveShape::Triangle})
    {
        for (const auto note : {0, 127})
        {
            SCOPED_TRACE (juzi::waveShapeNames[static_cast<int> (shape)] + " note " + juce::String (note));
            SynthHarness harness;
            harness.loadInit ();
            harness.setChoice ("oscShape1", static_cast<int> (shape));

            const auto output = harness.render (0.7, {noteOn (0.0, note, 1.0f), noteOff (0.3, note)});

            ASSERT_TRUE (allFinite (output));
            EXPECT_FALSE (containsDenormals (output));
            const auto outputGain = juce::Decibels::decibelsToGain (harness.getParameter ("outputVolume"));
            EXPECT_LE (peak (output), outputGain + 1.0e-6f);
            EXPECT_GT (rms (view (output, sampleRate, 0.0, 0.3)), 0.05);
            EXPECT_EQ (peak (view (output, sampleRate, 0.62, 0.7)), 0.0f);
        }
    }
}

TEST (MidiHandling, PitchWheelBendsHeldNotesByTwoSemitones)
{
    SynthHarness harness;
    harness.loadInit ();
    const auto output = harness.render (1.0, {noteOn (0.0, 69), pitchWheel (0.3, 16383), pitchWheel (0.6, 0)});

    EXPECT_NEAR (zeroCrossingFrequency (view (output, sampleRate, 0.1, 0.3), sampleRate), 440.0, 1.0);
    EXPECT_NEAR (zeroCrossingFrequency (view (output, sampleRate, 0.4, 0.6), sampleRate), semitonesAbove (440.0, 2.0),
                 1.0);
    EXPECT_NEAR (zeroCrossingFrequency (view (output, sampleRate, 0.7, 0.9), sampleRate), semitonesAbove (440.0, -2.0),
                 1.0);
}

TEST (MidiHandling, CentredPitchWheelRestoresThePitch)
{
    SynthHarness harness;
    harness.loadInit ();
    const auto output = harness.render (0.8, {noteOn (0.0, 69), pitchWheel (0.2, 12000), pitchWheel (0.4, 8192)});

    EXPECT_NEAR (zeroCrossingFrequency (view (output, sampleRate, 0.5, 0.75), sampleRate), 440.0, 1.0);
}

TEST (MidiHandling, PitchWheelMovedBeforeANoteAppliesToIt)
{
    SynthHarness harness;
    harness.loadInit ();
    const auto output = harness.render (0.5, {pitchWheel (0.0, 16383), noteOn (0.1, 69)});

    EXPECT_NEAR (zeroCrossingFrequency (view (output, sampleRate, 0.2, 0.45), sampleRate), semitonesAbove (440.0, 2.0),
                 1.0);
}

TEST (MidiHandling, PitchWheelOnlyBendsItsOwnChannel)
{
    SynthHarness harness;
    harness.loadInit ();
    const auto output = harness.render (0.5, {noteOn (0.0, 69, 1.0f, 1), pitchWheel (0.1, 16383, 2)});

    EXPECT_NEAR (zeroCrossingFrequency (view (output, sampleRate, 0.2, 0.45), sampleRate), 440.0, 1.0);
}

TEST (MidiHandling, ModWheelIsAModulationSourceForTheVca)
{
    SynthHarness harness;
    loadModWheelPatch (harness);
    const auto output = harness.render (1.5, {noteOn (0.0, 60), controller (0.5, 1, 64), controller (1.0, 1, 127)});

    EXPECT_NEAR (minAbs (view (output, sampleRate, 0.1, 0.5)), wheelLevel (0), 1.0e-4f);
    EXPECT_NEAR (minAbs (view (output, sampleRate, 0.6, 1.0)), wheelLevel (64), 1.0e-4f);
    EXPECT_NEAR (minAbs (view (output, sampleRate, 1.1, 1.5)), wheelLevel (127), 1.0e-4f);
}

TEST (MidiHandling, ModWheelIsAModulationSourceForTheFilter)
{
    SynthHarness harness;
    harness.loadInit ();
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Saw));
    harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
    harness.setParameter ("cutoff", 200.0f);
    harness.setParameter ("modModWheelToFilter", 1.0f);
    const auto output = harness.render (1.0, {noteOn (0.0, 48), controller (0.5, 1, 127)});

    const Spectrum closed (view (output, sampleRate, 0.2, 0.5), sampleRate);
    const Spectrum open (view (output, sampleRate, 0.7, 1.0), sampleRate);
    EXPECT_GT (open.bandPowerDb (2000.0, 10000.0), closed.bandPowerDb (2000.0, 10000.0) + 20.0);
}

TEST (MidiHandling, UnroutedModWheelChangesNothing)
{
    SynthHarness reference;
    loadGatePatch (reference);
    const auto expected = reference.render (0.5, {noteOn (0.0, 60)});

    SynthHarness harness;
    loadGatePatch (harness);
    EXPECT_TRUE (identical (harness.render (0.5, {noteOn (0.0, 60), controller (0.1, 1, 127)}), expected));
}

TEST (MidiHandling, ModWheelMovedBeforeANoteAppliesToIt)
{
    SynthHarness harness;
    loadModWheelPatch (harness);
    const auto output = harness.render (0.5, {controller (0.0, 1, 127), noteOn (0.1, 60)});

    EXPECT_NEAR (minAbs (view (output, sampleRate, 0.15, 0.45)), wheelLevel (127), 1.0e-4f);
}

TEST (MidiHandling, ModWheelOnlyAffectsItsOwnChannel)
{
    SynthHarness harness;
    loadModWheelPatch (harness);
    const auto output = harness.render (0.5, {noteOn (0.0, 60, 1.0f, 1), controller (0.1, 1, 127, 2)});

    EXPECT_NEAR (minAbs (view (output, sampleRate, 0.2, 0.5)), wheelLevel (0), 1.0e-4f);
}

TEST (MidiHandling, ModWheelChangesAreSmoothed)
{
    SynthHarness harness;
    loadModWheelPatch (harness);
    const auto output = harness.render (0.6, {noteOn (0.0, 60), controller (0.3, 1, 127)});

    // Unsmoothed, the level would jump by 0.5 in one sample; over the 10 ms ramp each step is tiny.
    const auto wheelSample = harness.secondsToSamples (0.3);
    auto largestStep = 0.0f;
    for (int i = wheelSample - 1; i < wheelSample + harness.secondsToSamples (0.05); ++i)
        largestStep = std::max (largestStep,
                                std::abs (std::abs (output.getSample (0, i + 1)) - std::abs (output.getSample (0, i))));
    EXPECT_LT (largestStep, 0.01f);
}

TEST (MidiHandling, OnScreenWheelsPlayLikeMidiOnChannelOne)
{
    SynthHarness harness;
    loadModWheelPatch (harness);
    auto& processor = harness.getProcessor ();

    processor.setOnScreenModWheel (127);
    processor.setOnScreenPitchWheel (16383);
    EXPECT_EQ (processor.getModWheelPosition (), 127);
    EXPECT_EQ (processor.getPitchWheelPosition (), 16383);

    const auto output = harness.render (0.5, {noteOn (0.0, 69)});
    EXPECT_NEAR (minAbs (view (output, sampleRate, 0.1, 0.45)), wheelLevel (127), 1.0e-4f);
    EXPECT_NEAR (zeroCrossingFrequency (view (output, sampleRate, 0.1, 0.45), sampleRate), semitonesAbove (440.0, 2.0),
                 1.0);
}

TEST (MidiHandling, ReportsTheLatestWheelPositionsFromMidi)
{
    SynthHarness harness;
    harness.loadInit ();
    auto& processor = harness.getProcessor ();
    EXPECT_EQ (processor.getPitchWheelPosition (), 8192);
    EXPECT_EQ (processor.getModWheelPosition (), 0);

    harness.render (0.1, {pitchWheel (0.01, 3000, 5), controller (0.02, 1, 90, 3)});
    EXPECT_EQ (processor.getPitchWheelPosition (), 3000);
    EXPECT_EQ (processor.getModWheelPosition (), 90);
}
