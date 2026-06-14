#include <gtest/gtest.h>
#include <juzi/juzi.h>
#include <iostream>
#include <memory>

TEST(SynthVoiceTest, ProducesSoundWhenNoteIsPlayed)
{
    std::cout << "Running SynthVoiceTest.ProducesSoundWhenNoteIsPlayed" << std::endl;

    juce::Synthesiser synth;
    synth.addVoice (std::make_unique<juzi::SynthVoice>().release());
    synth.addSound (std::make_unique<juzi::SynthSound>().release());
    synth.setCurrentPlaybackSampleRate (44100.0);

    juce::MidiBuffer midiBuffer;
    midiBuffer.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);

    juce::AudioBuffer<float> buffer (2, 512);
    buffer.clear();

    synth.renderNextBlock (buffer, midiBuffer, 0, 512);

    float maxLevel = buffer.getMagnitude (0, 512);
    EXPECT_GT (maxLevel, 0.0f);
}
