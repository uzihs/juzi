#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace juzi
{

struct PluginProcessorTestAccess
{
    static int getLfoDisplayBufferSize (const PluginProcessor& processor)
    {
        return processor.lfoDisplayBuf.getNumSamples ();
    }

    static const float* getLfoDisplayBufferData (const PluginProcessor& processor)
    {
        return processor.lfoDisplayBuf.getReadPointer (0);
    }
};

} // namespace juzi

TEST (PluginProcessorTest, KeepsPreparedLfoDisplayBufferSizeWhileProcessing)
{
    juzi::PluginProcessor processor;
    constexpr int preparedBlockSize = 64;
    processor.prepareToPlay (44100.0, preparedBlockSize);
    const auto* preparedBufferData = juzi::PluginProcessorTestAccess::getLfoDisplayBufferData (processor);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> shortBuffer (2, preparedBlockSize / 2);
    processor.processBlock (shortBuffer, midi);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferSize (processor), preparedBlockSize);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferData (processor), preparedBufferData);

    juce::AudioBuffer<float> oversizedBuffer (2, preparedBlockSize * 2 + 17);
    processor.processBlock (oversizedBuffer, midi);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferSize (processor), preparedBlockSize);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferData (processor), preparedBufferData);
}

TEST (PluginProcessorTest, ProvidesVisualizationSamplesWithoutAnOpenEditor)
{
    juzi::PluginProcessor processor;
    constexpr int blockSize = 64;
    processor.prepareToPlay (48000.0, blockSize);

    for (int lfo = 0; lfo < juzi::numLfos; ++lfo)
    {
        auto* shape = processor.apvts.getParameter (juzi::Parameters::lfoShapeId (lfo));
        ASSERT_NE (shape, nullptr);
        shape->setValueNotifyingHost (shape->convertTo0to1 (2.0f));
    }

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);
    processor.processBlock (buffer, midi);

    std::array<float, blockSize> oscilloscopeSamples{};
    EXPECT_EQ (processor.popOscilloscopeSamples (oscilloscopeSamples.data (), blockSize), blockSize);

    for (size_t lfo = 0; lfo < juzi::numLfos; ++lfo)
    {
        std::array<float, blockSize> lfoSamples{};
        EXPECT_EQ (processor.popLfoDisplaySamples (lfo, lfoSamples.data (), blockSize), blockSize);
        EXPECT_TRUE (std::any_of (lfoSamples.begin (), lfoSamples.end (),
                                  [] (float sample) { return std::isfinite (sample) && std::abs (sample) > 1.0e-6f; }));
    }
}
