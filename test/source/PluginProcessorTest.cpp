#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include <array>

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
    processor.visualisationActive.store (true);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> shortBuffer (2, preparedBlockSize / 2);
    processor.processBlock (shortBuffer, midi);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferSize (processor), preparedBlockSize);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferData (processor), preparedBufferData);
    std::array<float, preparedBlockSize> samples{};
    EXPECT_EQ (processor.lfoVisualiserSamples[0].readSamples (samples.data (), static_cast<int> (samples.size ())),
               preparedBlockSize / 2);

    juce::AudioBuffer<float> oversizedBuffer (2, preparedBlockSize * 2 + 17);
    processor.processBlock (oversizedBuffer, midi);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferSize (processor), preparedBlockSize);
    EXPECT_EQ (juzi::PluginProcessorTestAccess::getLfoDisplayBufferData (processor), preparedBufferData);
    EXPECT_EQ (processor.lfoVisualiserSamples[0].readSamples (samples.data (), static_cast<int> (samples.size ())),
               static_cast<int> (samples.size ()));
}
