#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

namespace
{
using namespace juzi::test;

void loadInit (SynthHarness& harness)
{
    harness.loadInit ();
    harness.setParameter ("outputVolume", 1.0f);
}
} // namespace

TEST (KnownIssues, SimultaneousNotesDoNotClip)
{
    SynthHarness harness;
    loadInit (harness);
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Square));
    harness.setParameter ("attack1", 0.01f);
    harness.setParameter ("decay1", 0.01f);
    harness.setParameter ("sustain1", 1.0f);

    const auto audio = harness.render (0.2, {noteOn (0.0, 60), noteOn (0.0, 72)});
    EXPECT_LE (peak (audio), 1.0f);
}

TEST (KnownIssues, ChordsDoNotClip)
{
    // Issues #18 and #9: prevent polyphonic summing from exceeding full scale.
    SynthHarness harness;
    loadInit (harness);
    std::vector<TimedMidi> events;
    for (const auto note : {48, 55, 60, 64, 67, 72, 76, 79})
        events.push_back (noteOn (0.0, note));
    const auto audio = harness.render (0.5, events);
    EXPECT_LE (peak (audio), 1.0f);
}

TEST (KnownIssues, LimiterRecoversSmoothlyAfterOverload)
{
    constexpr double sampleRate = 48000.0;
    constexpr double overloadDuration = 0.1;
    constexpr double recoveryDuration = 0.2;
    constexpr int releaseWindowSamples = 480;
    const std::vector<TimedMidi> chord{noteOn (0.0, 48), noteOn (0.0, 55), noteOn (0.0, 60), noteOn (0.0, 64),
                                       noteOn (0.0, 67), noteOn (0.0, 72), noteOn (0.0, 76), noteOn (0.0, 79)};

    SynthHarness recovering (sampleRate);
    loadInit (recovering);
    recovering.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Square));
    recovering.setParameter ("attack1", 0.01f);
    recovering.setParameter ("decay1", 0.01f);
    recovering.setParameter ("sustain1", 1.0f);
    recovering.setParameter ("outputVolume", 0.0f);
    const auto overloaded = recovering.render (overloadDuration, chord);
    EXPECT_NEAR (peak (overloaded), 1.0f, 1.0e-3f);

    recovering.setParameter ("outputVolume", -24.0f);
    const auto recovery = recovering.render (recoveryDuration);

    SynthHarness reference (sampleRate);
    loadInit (reference);
    reference.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Square));
    reference.setParameter ("attack1", 0.01f);
    reference.setParameter ("decay1", 0.01f);
    reference.setParameter ("sustain1", 1.0f);
    reference.setParameter ("outputVolume", -24.0f);
    const auto baseline = reference.render (overloadDuration + recoveryDuration, chord);
    ASSERT_LT (peak (baseline), 1.0f);

    const auto recoveryStart = recovering.secondsToSamples (overloadDuration);
    std::vector<double> gainRatios;
    for (int start = 0; start < recovery.getNumSamples (); start += releaseWindowSamples)
    {
        const auto* recoveredSamples = recovery.getReadPointer (0, start);
        const auto* baselineSamples = baseline.getReadPointer (0, recoveryStart + start);
        gainRatios.push_back (rms (recoveredSamples, releaseWindowSamples) /
                              rms (baselineSamples, releaseWindowSamples));
    }

    ASSERT_EQ (gainRatios.size (), 20u);
    EXPECT_LT (gainRatios.front (), 0.95);
    for (size_t i = 1; i < gainRatios.size (); ++i)
        EXPECT_GT (gainRatios[i], gainRatios[i - 1]);

    const auto recoveredAfterRelease = gainRatios[4];
    const auto releaseProgress = (recoveredAfterRelease - gainRatios.front ()) / (1.0 - gainRatios.front ());
    EXPECT_GT (releaseProgress, 0.4);
    EXPECT_LT (releaseProgress, 0.8);
    EXPECT_GT (gainRatios.back (), 0.95);
}

TEST (KnownIssues, DISABLED_RetriggeringSameNoteDoesNotBuildUp)
{
    // Issue #17: repeated note-ons for one key must not accumulate duplicate active voices.
    SynthHarness harness;
    loadInit (harness);
    std::vector<TimedMidi> events;
    for (int i = 0; i < 12; ++i)
        events.push_back (noteOn (0.01 * i, 60));
    const auto audio = harness.render (0.5, events);
    EXPECT_LE (peak (audio), 1.0f);
}

TEST (KnownIssues, DISABLED_VoiceStealingIsClickFreeAndDoesNotAllocate)
{
    // Voice stealing: JUCE's Synthesiser must replace the oldest unprotected voice without a click or allocation.
    SynthHarness harness;
    loadInit (harness);
    std::vector<TimedMidi> events;
    for (int note = 40; note < 49; ++note)
        events.push_back (noteOn (note == 48 ? 0.2 : 0.0, note));
    const auto audio = harness.render (0.5, events);
    EXPECT_TRUE (allFinite (audio));
    EXPECT_LT (maxSecondDifference (view (audio, 48000.0, 0.19, 0.21)), 0.1f);
}

TEST (KnownIssues, DISABLED_ReprepareDoesNotLeaveKeyboardNotesStuck)
{
    // Issue #63: prepareToPlay must clear held on-screen-keyboard notes as well as MIDI state.
    juzi::PluginProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    processor.keyboardState.noteOn (1, 60, 1.0f);
    processor.prepareToPlay (44100.0, 256);
    EXPECT_FALSE (processor.keyboardState.isNoteOn (1, 60));
}

TEST (KnownIssues, DISABLED_PitchBendAndModWheelRespond)
{
    // Issue #64: pitch wheel changes oscillator pitch and mod wheel changes the modulation signal.
    SynthHarness harness;
    loadInit (harness);
    const auto audio = harness.render (0.5, {noteOn (0.0, 69), pitchWheel (0.2, 16383)});
    EXPECT_GT (zeroCrossingFrequency (view (audio, 48000.0, 0.3, 0.45), 48000.0), 440.0);
}

TEST (KnownIssues, DISABLED_HighSawNotesHaveNoAudibleAliasing)
{
    // Issue #7: band-limited oscillator output must suppress folded harmonics at high pitches.
    SynthHarness harness;
    loadInit (harness);
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Saw));
    const auto audio = harness.render (0.5, {noteOn (0.0, 108)});
    EXPECT_LT (Spectrum (view (audio, 48000.0, 0.1, 0.45), 48000.0)
                   .inharmonicPowerDb (juce::MidiMessage::getMidiNoteInHertz (108)),
               -60.0);
}

TEST (KnownIssues, DISABLED_DefaultParameterStateStartsWithClickFreeEnvelope)
{
    // Default state vs Init: the processor's parameter defaults must not start a note abruptly.
    SynthHarness harness;
    const auto audio = harness.render (0.5, {noteOn (0.0, 60)});
    EXPECT_LT (maxSecondDifference (view (audio, 48000.0, 0.0, 0.01)), 0.02f);
}

TEST (KnownIssues, DISABLED_VolumeAndMixerChangesAreSmoothed)
{
    // Smoothing: output volume and oscillator mixer automation must not create zipper-noise steps.
    SynthHarness harness;
    loadInit (harness);
    const auto before = harness.render (0.1, {noteOn (0.0, 60)});
    harness.setParameter ("outputVolume", 0.0f);
    const auto after = harness.render (0.1);
    const auto jump = std::abs (after.getSample (0, 0) - before.getSample (0, before.getNumSamples () - 1));
    EXPECT_LT (jump, 0.02f);
}

TEST (KnownIssues, DISABLED_MissingPresetParametersResetToDefaults)
{
    // Missing preset params: loading an older/incomplete state must restore omitted values to defaults.
    SynthHarness harness;
    harness.loadInit ();
    harness.setParameter ("noiseLevel", 0.7f);
    auto state = harness.getProcessor ().apvts.copyState ();
    const auto noise = state.getChildWithProperty ("id", "noiseLevel");
    if (noise.isValid ())
        state.removeChild (noise, nullptr);
    harness.getProcessor ().apvts.replaceState (state);
    EXPECT_FLOAT_EQ (harness.getParameter ("noiseLevel"),
                     harness.getProcessor ().apvts.getParameter ("noiseLevel")->getDefaultValue ());
}

TEST (KnownIssues, DISABLED_FilterRemainsStableAtLowSampleRates)
{
    // Low-sample-rate filter: clamp cutoff to a stable range below Nyquist and remain finite.
    SynthHarness harness (8000.0, 128);
    loadInit (harness);
    harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
    harness.setParameter ("cutoff", 20000.0f);
    const auto audio = harness.render (1.0, {noteOn (0.0, 108)});
    EXPECT_TRUE (allFinite (audio));
    EXPECT_LT (peak (audio), 2.0f);
}
