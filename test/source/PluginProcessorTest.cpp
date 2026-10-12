#include <gtest/gtest.h>
#include <juzi/juzi.h>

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

    juce::AudioVisualiserComponent visualiser (1);
    processor.lfoVisualisers[0].store (&visualiser);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> shortBuffer (2, preparedBlockSize / 2);
    processor.processBlock (shortBuffer, midi);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferSize (processor), preparedBlockSize);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferData (processor), preparedBufferData);

    juce::AudioBuffer<float> oversizedBuffer (2, preparedBlockSize * 2 + 17);
    processor.processBlock (oversizedBuffer, midi);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferSize (processor), preparedBlockSize);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferData (processor), preparedBufferData);

    processor.lfoVisualisers[0].store (nullptr);
}
