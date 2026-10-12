#include <gtest/gtest.h>
#include <juzi/juzi.h>
#include <iostream>
#include <memory>

#include "helpers/AudioAnalysis.h"

#include <vector>

TEST (SynthVoiceTest, ProducesSoundWhenNoteIsPlayed)
{
    std::cout << "Running SynthVoiceTest.ProducesSoundWhenNoteIsPlayed" << std::endl;

    juce::Synthesiser synth;
    synth.addVoice (std::make_unique<juzi::SynthVoice> ().release ());
    synth.addSound (std::make_unique<juzi::SynthSound> ().release ());
    synth.setCurrentPlaybackSampleRate (44100.0);

    juce::MidiBuffer midiBuffer;
    midiBuffer.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);

    constexpr int numSamples = 512;
    juce::AudioBuffer<float> buffer (2, numSamples);
    buffer.clear ();

    synth.renderNextBlock (buffer, midiBuffer, 0, numSamples);

    float maxLevel = buffer.getMagnitude (0, numSamples);
    EXPECT_GT (maxLevel, 0.0f);
}

// ── Voice behaviour ─────────────────────────────────────────────────────────────

namespace
{
using ModAmounts = std::array<std::array<float, juzi::numModDests>, juzi::numModSources>;

ModAmounts adsr1ToVca (float amount)
{
    ModAmounts amounts{};
    amounts[0][static_cast<size_t> (juzi::ModDest::Vca)] = amount;
    return amounts;
}

// A juce::Synthesiser with Juzi voices, driven directly (no processor, no parameters).
class VoiceRig
{
public:
    explicit VoiceRig (int numVoices = 1, double rate = 48000.0) : sampleRate (rate)
    {
        for (int i = 0; i < numVoices; ++i)
        {
            auto voice = std::make_unique<juzi::SynthVoice> ();
            voice->prepareFilter (sampleRate, 512);
            voices.push_back (voice.get ());
            synth.addVoice (voice.release ());
        }

        synth.addSound (std::make_unique<juzi::SynthSound> ().release ());
        synth.setCurrentPlaybackSampleRate (sampleRate);
    }

    template <typename Fn> void forEachVoice (Fn&& fn)
    {
        for (auto* voice : voices)
            fn (*voice);
    }

    juce::AudioBuffer<float> render (double seconds, int numChannels = 2)
    {
        const auto numSamples = static_cast<int> (seconds * sampleRate);
        juce::AudioBuffer<float> buffer (numChannels, numSamples);
        buffer.clear ();
        juce::MidiBuffer noMidi;

        for (int start = 0; start < numSamples; start += 512)
            synth.renderNextBlock (buffer, noMidi, start, std::min (512, numSamples - start));

        return buffer;
    }

    double sampleRate;
    juce::Synthesiser synth;
    std::vector<juzi::SynthVoice*> voices;
};

struct OtherSound final : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};
} // namespace

TEST (SynthVoice, CanPlayAnyNonNullSound)
{
    // The processor only ever adds a juzi::SynthSound, so the voice doesn't type-check sounds.
    juzi::SynthVoice voice;
    juce::SynthesiserSound::Ptr juziSound (std::make_unique<juzi::SynthSound> ().release ());
    juce::SynthesiserSound::Ptr otherSound (std::make_unique<OtherSound> ().release ());

    EXPECT_TRUE (voice.canPlaySound (juziSound.get ()));
    EXPECT_TRUE (voice.canPlaySound (otherSound.get ()));
    EXPECT_FALSE (voice.canPlaySound (nullptr));
}

TEST (SynthVoice, IsSilentWithoutNotes)
{
    VoiceRig rig;
    EXPECT_TRUE (juzi::test::isSilent (rig.render (0.5)));
}

TEST (SynthVoice, PlaysThePitchOfTheMidiNote)
{
    for (auto [note, frequency] :
         {std::pair{69, 440.0}, std::pair{57, 220.0}, std::pair{81, 880.0}, std::pair{60, 261.6256}})
    {
        VoiceRig rig;
        rig.synth.noteOn (1, note, 1.0f);
        const auto output = rig.render (1.0);
        const auto measured =
            juzi::test::zeroCrossingFrequency (juzi::test::view (output, rig.sampleRate, 0.1, 1.0), rig.sampleRate);
        EXPECT_NEAR (measured, frequency, frequency * 1.0e-4) << "note " << note;
    }
}

TEST (SynthVoice, VelocityScalesTheOutputLinearly)
{
    auto peakForVelocity = [] (float velocity)
    {
        VoiceRig rig;
        rig.synth.noteOn (1, 69, velocity);
        return juzi::test::peak (rig.render (0.2));
    };

    const auto full = peakForVelocity (1.0f);
    EXPECT_NEAR (full, 1.0f, 1.0e-3f);
    EXPECT_NEAR (peakForVelocity (0.5f) / full, 0.5f, 1.0e-3f);
    EXPECT_NEAR (peakForVelocity (0.1f) / full, 0.1f, 1.0e-3f);
}

TEST (SynthVoice, AddsToExistingBufferContentInsteadOfOverwriting)
{
    VoiceRig reference, mixed;
    reference.synth.noteOn (1, 69, 1.0f);
    mixed.synth.noteOn (1, 69, 1.0f);

    juce::AudioBuffer<float> alone (2, 1024), onTop (2, 1024);
    alone.clear ();

    for (int ch = 0; ch < 2; ++ch)
        juce::FloatVectorOperations::fill (onTop.getWritePointer (ch), 0.25f, 1024);

    juce::MidiBuffer noMidi;
    reference.synth.renderNextBlock (alone, noMidi, 0, 1024);
    mixed.synth.renderNextBlock (onTop, noMidi, 0, 1024);

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 1024; ++i)
            ASSERT_NEAR (onTop.getSample (ch, i), alone.getSample (ch, i) + 0.25f, 1.0e-6f);
}

TEST (SynthVoice, RendersOnlyTheRequestedRegion)
{
    VoiceRig rig;
    rig.synth.noteOn (1, 69, 1.0f);

    juce::AudioBuffer<float> buffer (2, 512);
    buffer.clear ();
    juce::MidiBuffer noMidi;
    rig.synth.renderNextBlock (buffer, noMidi, 100, 200);

    for (int ch = 0; ch < 2; ++ch)
    {
        EXPECT_FLOAT_EQ (juzi::test::peak (buffer.getReadPointer (ch), 100), 0.0f);
        EXPECT_GT (juzi::test::peak (buffer.getReadPointer (ch) + 100, 200), 0.1f);
        EXPECT_FLOAT_EQ (juzi::test::peak (buffer.getReadPointer (ch) + 300, 212), 0.0f);
    }
}

TEST (SynthVoice, WritesTheSameSignalToEveryChannel)
{
    VoiceRig rig;
    rig.synth.noteOn (1, 64, 0.7f);
    const auto output = rig.render (0.3, 4);
    EXPECT_TRUE (juzi::test::channelsAreIdentical (output));
}

TEST (SynthVoice, ReleasedVoiceBecomesFreeOnceTheEnvelopesFinish)
{
    VoiceRig rig;
    rig.forEachVoice ([] (auto& v) { v.setModAmounts (adsr1ToVca (1.0f)); });

    rig.synth.noteOn (1, 69, 1.0f);
    rig.render (0.5);
    rig.synth.noteOff (1, 69, 0.0f, true);

    // Both envelopes default to a 0.3 s release.
    rig.render (0.25);
    EXPECT_TRUE (rig.voices[0]->isVoiceActive ());

    rig.render (0.1);
    EXPECT_FALSE (rig.voices[0]->isVoiceActive ());
    EXPECT_TRUE (juzi::test::isSilent (rig.render (0.1)));
}

TEST (SynthVoice, HardStopFreesTheVoiceImmediately)
{
    VoiceRig rig;
    rig.synth.noteOn (1, 69, 1.0f);
    rig.render (0.2);

    rig.synth.noteOff (1, 69, 0.0f, false);
    EXPECT_FALSE (rig.voices[0]->isVoiceActive ());
    EXPECT_TRUE (juzi::test::isSilent (rig.render (0.1)));
}

TEST (SynthVoice, VcaAmountBlendsBetweenUnityAndTheEnvelope)
{
    // ADSR 1 decays to a sustain of 0, so the VCA gain settles at (1 - amount).
    for (auto amount : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f})
    {
        VoiceRig rig;
        rig.forEachVoice (
            [amount] (auto& v)
            {
                v.setAdsrParameters (0, {0.01f, 0.01f, 0.0f, 0.01f});
                v.setModAmounts (adsr1ToVca (amount));
            });

        rig.synth.noteOn (1, 69, 1.0f);
        const auto output = rig.render (0.2);
        EXPECT_NEAR (juzi::test::peak (juzi::test::view (output, rig.sampleRate, 0.1, 0.2)), 1.0f - amount, 2.0e-3f)
            << "amount " << amount;
    }
}

TEST (SynthVoice, NegativeVcaAmountNeverBoostsAboveUnity)
{
    VoiceRig rig;
    rig.forEachVoice (
        [] (auto& v)
        {
            v.setAdsrParameters (0, {0.01f, 0.01f, 0.0f, 0.01f});
            v.setModAmounts (adsr1ToVca (-1.0f));
        });

    rig.synth.noteOn (1, 69, 1.0f);
    EXPECT_LE (juzi::test::peak (rig.render (0.3)), 1.0f);
}

TEST (SynthVoice, SecondOscillatorAndNoiseAreMixedIn)
{
    {
        VoiceRig rig;
        rig.forEachVoice ([] (auto& v) { v.setMixLevels (0.0f, 1.0f, 0.0f); });
        rig.synth.noteOn (1, 69, 1.0f);
        const auto output = rig.render (0.5);
        EXPECT_NEAR (
            juzi::test::zeroCrossingFrequency (juzi::test::view (output, rig.sampleRate, 0.1, 0.5), rig.sampleRate),
            440.0, 0.1);
    }
    {
        VoiceRig rig;
        rig.forEachVoice ([] (auto& v) { v.setMixLevels (0.0f, 0.0f, 0.5f); });
        rig.synth.noteOn (1, 69, 1.0f);
        const auto output = rig.render (0.5);
        EXPECT_GT (juzi::test::rms (juzi::test::view (output)), 0.1);
        EXPECT_LE (juzi::test::peak (output), 0.5f);
    }
    {
        VoiceRig rig;
        rig.forEachVoice ([] (auto& v) { v.setMixLevels (0.0f, 0.0f, 0.0f); });
        rig.synth.noteOn (1, 69, 1.0f);
        EXPECT_TRUE (juzi::test::isSilent (rig.render (0.5)));
    }
}

TEST (SynthVoice, EnvelopeSettingsChangedDuringANoteApplyFromTheNextNote)
{
    // Changing ADSR parameters mid-note would make the envelope jump (an audible click), so the
    // voice only picks them up when the next note starts.
    VoiceRig rig;
    rig.forEachVoice (
        [] (auto& v)
        {
            v.setAdsrParameters (0, {1.0f, 0.1f, 1.0f, 0.1f});
            v.setModAmounts (adsr1ToVca (1.0f));
        });

    rig.synth.noteOn (1, 69, 1.0f);
    rig.render (0.2);
    rig.forEachVoice ([] (auto& v) { v.setAdsrParameters (0, {0.01f, 0.1f, 1.0f, 0.1f}); });
    const auto stillRising = rig.render (0.1);

    // Halfway through a 1 s attack the level is still about 0.2-0.3.
    EXPECT_NEAR (juzi::test::peak (stillRising), 0.3f, 0.02f);

    rig.synth.noteOff (1, 69, 0.0f, false);
    rig.synth.noteOn (1, 69, 1.0f);
    const auto nextNote = rig.render (0.05);
    EXPECT_NEAR (juzi::test::peak (juzi::test::view (nextNote, rig.sampleRate, 0.02, 0.05)), 1.0f, 1.0e-3f);
}
