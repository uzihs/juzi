#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <array>

namespace
{
using namespace juzi::test;

void loadInit (SynthHarness& harness)
{
    harness.loadInit ();
    harness.setParameter ("outputVolume", 1.0f);
}

float secondDifferenceAcrossBoundary (const juce::AudioBuffer<float>& before, const juce::AudioBuffer<float>& after)
{
    constexpr int radius = 4;
    std::array<float, radius * 2> aroundBoundary{};
    for (int i = 0; i < radius; ++i)
    {
        aroundBoundary[static_cast<size_t> (i)] = before.getSample (0, before.getNumSamples () - radius + i);
        aroundBoundary[static_cast<size_t> (radius + i)] = after.getSample (0, i);
    }
    return maxSecondDifference (aroundBoundary.data (), static_cast<int> (aroundBoundary.size ()));
}

float steadyStateSecondDifference (const juce::AudioBuffer<float>& audio)
{
    return maxSecondDifference (view (audio, 48000.0, 0.05, 0.1));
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
    harness.setParameter ("attack1", 0.01f);
    harness.setParameter ("attack2", 0.01f);
    std::vector<TimedMidi> events;
    size_t voiceIndex = 0;
    for (const auto note : {48, 55, 60, 64, 67, 72, 76, 79})
    {
        events.push_back (noteOn (0.0, note));
        events.push_back (noteOff (voiceIndex++ < 4 ? 0.25 : 0.6, note));
    }
    const auto audio = harness.render (1.0, events);
    EXPECT_LE (peak (audio), 1.0f);

    const auto steady = maxSecondDifference (view (audio, 48000.0, 0.15, 0.16));
    const auto release = maxSecondDifference (view (audio, 48000.0, 0.25, 0.26));
    const auto recovery = maxSecondDifference (view (audio, 48000.0, 0.55, 0.56));
    EXPECT_LE (release, steady + 0.1f) << "limiting added a discontinuity when the chord was released";
    EXPECT_LE (recovery, steady + 0.1f) << "headroom recovery added a discontinuity while notes were held";
}

TEST (KnownIssues, StaggeredNotesDoNotClipDuringHeadroomTransition)
{
    SynthHarness harness;
    loadInit (harness);
    harness.setParameter ("attack1", 0.0f);
    harness.setParameter ("oscLevel1", 1.0f);
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Square));

    const auto audio = harness.render (0.5, {noteOn (0.0, 60), noteOn (0.2, 60)});
    EXPECT_LE (peak (audio), 1.0f);
}

TEST (KnownIssues, UnroutedEnvelopeTailDoesNotCountAsPolyphony)
{
    SynthHarness harness;
    loadInit (harness);
    harness.setParameter ("release1", 0.01f);
    harness.setParameter ("release2", 1.0f);
    const auto audio = harness.render (0.5, {noteOn (0.0, 60), noteOff (0.05, 60), noteOn (0.2, 60)});

    SynthHarness reference;
    loadInit (reference);
    const auto alone = reference.render (0.5, {noteOn (0.2, 60)});

    EXPECT_NEAR (rms (view (audio, 48000.0, 0.25, 0.3)), rms (view (alone, 48000.0, 0.25, 0.3)), 1.0e-4);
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

TEST (KnownIssues, DISABLED_ReprepareDoesNotLeaveKeyboardNotesStuck)
{
    // Issue #63: prepareToPlay must clear held on-screen-keyboard notes as well as MIDI state.
    juzi::PluginProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    processor.keyboardState.noteOn (1, 60, 1.0f);
    processor.prepareToPlay (44100.0, 256);
    EXPECT_FALSE (processor.keyboardState.isNoteOn (1, 60));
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

TEST (KnownIssues, VolumeAndMixerChangesAreSmoothed)
{
    // Issue #14: block-boundary gain changes must not create audible discontinuities.
    SynthHarness harness;
    loadInit (harness);
    const auto beforeVolumeChange = harness.render (0.1, {noteOn (0.0, 60)});
    harness.setParameter ("outputVolume", -60.0f);
    const auto afterVolumeChange = harness.render (0.02);
    EXPECT_LE (secondDifferenceAcrossBoundary (beforeVolumeChange, afterVolumeChange),
               steadyStateSecondDifference (beforeVolumeChange) * 2.0f + 0.02f);

    harness.setParameter ("outputVolume", 0.0f);
    harness.render (0.02);
    const auto beforeMixerChange = harness.render (0.1);
    harness.setParameter ("oscLevel1", 0.0f);
    const auto afterMixerChange = harness.render (0.02);
    EXPECT_LE (secondDifferenceAcrossBoundary (beforeMixerChange, afterMixerChange),
               steadyStateSecondDifference (beforeMixerChange) * 2.0f + 0.02f);
}

TEST (KnownIssues, FilterCutoffChangesAreSmoothed)
{
    SynthHarness harness;
    loadInit (harness);
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Saw));
    harness.setChoice ("filterType", static_cast<int> (juzi::FilterType::LowPass));
    harness.setChoice ("oscShape1", static_cast<int> (juzi::WaveShape::Saw));
    harness.setParameter ("cutoff", 20000.0f);
    const auto before = harness.render (0.1, {noteOn (0.0, 60)});
    harness.setParameter ("cutoff", 100.0f);
    const auto after = harness.render (0.02);
    // An abrupt jump to 100 Hz removes the saw's edges within a sample; a ramp keeps them for a few milliseconds.
    EXPECT_GT (maxSecondDifference (view (after, 48000.0, 0.0, 0.006)), 0.25f);
    EXPECT_LE (secondDifferenceAcrossBoundary (before, after), steadyStateSecondDifference (before) * 2.0f + 0.02f);
    // A low-pass step is continuous at the boundary, so check the ramp instead: while the cutoff is still sweeping
    // down, the harmonics must survive; an abrupt 100 Hz cutoff would already have removed them.
    EXPECT_GE (rms (view (after, 48000.0, 0.002, 0.004)), rms (view (before, 48000.0, 0.05, 0.1)));
}

TEST (KnownIssues, ModulationAmountChangesAreSmoothed)
{
    SynthHarness harness;
    loadInit (harness);
    harness.setParameter ("lfoRate1", 5.0f);
    harness.setParameter ("lfoDepth1", 1.0f);
    const auto before = harness.render (0.1, {noteOn (0.0, 60)});
    harness.setParameter ("modLFO1ToVCA", 1.0f);
    const auto after = harness.render (0.02);
    EXPECT_LE (secondDifferenceAcrossBoundary (before, after), steadyStateSecondDifference (before) * 2.0f + 0.02f);
}

TEST (KnownIssues, PitchBendAndModWheelRespond)
{
    // Issue #64: pitch wheel changes oscillator pitch and mod wheel changes the modulation signal.
    SynthHarness bend;
    loadInit (bend);
    const auto bent = bend.render (0.5, {noteOn (0.0, 69), pitchWheel (0.2, 16383)});
    EXPECT_GT (zeroCrossingFrequency (view (bent, 48000.0, 0.3, 0.45), 48000.0), 440.0);

    SynthHarness wheel;
    loadInit (wheel);
    wheel.setParameter ("modADSR1ToVCA", 0.0f);
    wheel.setParameter ("modLFO1ToVCA", 1.0f);
    wheel.setParameter ("lfoRate1", 4.0f);
    wheel.setParameter ("lfoDepth1", 0.5f);
    const auto modulated = wheel.render (1.0, {noteOn (0.0, 69), controller (0.5, 1, 127)});
    EXPECT_GT (peak (view (modulated, 48000.0, 0.7, 1.0)), 1.5f * peak (view (modulated, 48000.0, 0.2, 0.5)));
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
