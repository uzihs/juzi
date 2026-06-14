#include <gtest/gtest.h>
#include <juzi/juzi.h>
#include <iostream>

TEST(SynthVoiceTest, ProducesSoundWhenNoteIsPlayed)
{
    std::cout << "Running SynthVoiceTest.ProducesSoundWhenNoteIsPlayed" << std::endl;

    juce::Synthesiser synth;
    synth.addVoice (new juzi::SynthVoice());
    synth.addSound (new juzi::SynthSound());
    synth.setCurrentPlaybackSampleRate (44100.0);

    juce::MidiBuffer midiBuffer;
    midiBuffer.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);

    constexpr int numSamples = 512;
    juce::AudioBuffer<float> buffer (2, numSamples);
    buffer.clear();

    synth.renderNextBlock (buffer, midiBuffer, 0, numSamples);

    float maxLevel = buffer.getMagnitude (0, numSamples);
    EXPECT_GT (maxLevel, 0.0f);
}
