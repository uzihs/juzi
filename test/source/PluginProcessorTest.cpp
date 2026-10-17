#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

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

    std::array<float, preparedBlockSize * 3> samples{};
    EXPECT_EQ (processor.lfoDisplaySamples[0].popSamples (samples.data (), static_cast<int> (samples.size ())),
               shortBuffer.getNumSamples () + oversizedBuffer.getNumSamples ());
}

TEST (VisualisationBuffer, EmptyReadsAndZeroLengthTransfersAreSafe)
{
    juzi::VisualisationBuffer queue;
    std::array<float, 4> samples{1.0f, 2.0f, 3.0f, 4.0f};
    EXPECT_EQ (queue.popSamples (samples.data (), 4), 0);
    queue.pushSamples (samples.data (), 0);
    EXPECT_EQ (queue.popSamples (samples.data (), 0), 0);
    queue.pushSamples (samples.data (), 4);
    EXPECT_EQ (queue.popSamples (samples.data (), 0), 0);
    std::array<float, 4> output{};
    EXPECT_EQ (queue.popSamples (output.data (), 4), 4);
    EXPECT_EQ (output, samples);
}

TEST (VisualisationBuffer, PreservesSampleOrderAcrossWraparoundAndPartialReads)
{
    juzi::VisualisationBuffer queue;
    std::array<float, juzi::VisualisationBuffer::capacity + 1000> samples{};
    std::iota (samples.begin (), samples.end (), 0.0f);
    queue.pushSamples (samples.data (), juzi::VisualisationBuffer::capacity - 1000);
    std::array<float, juzi::VisualisationBuffer::capacity - 2000> first{};
    ASSERT_EQ (queue.popSamples (first.data (), static_cast<int> (first.size ())), static_cast<int> (first.size ()));
    EXPECT_TRUE (std::equal (first.begin (), first.end (), samples.begin ()));
    queue.pushSamples (samples.data () + juzi::VisualisationBuffer::capacity - 1000, 2000);
    std::array<float, 3000> rest{};
    ASSERT_EQ (queue.popSamples (rest.data (), 3000), 3000);
    EXPECT_TRUE (std::equal (rest.begin (), rest.end (), samples.begin () + static_cast<int> (first.size ())));
    EXPECT_EQ (queue.popSamples (rest.data (), 3000), 0);
}

TEST (VisualisationBuffer, FullQueueDropsNewSamplesAndResumesAfterReading)
{
    juzi::VisualisationBuffer queue;
    std::array<float, juzi::VisualisationBuffer::capacity + 100> samples{};
    std::iota (samples.begin (), samples.end (), 0.0f);
    queue.pushSamples (samples.data (), static_cast<int> (samples.size ()));
    const std::array<float, 2> next{10.0f, 20.0f};
    queue.pushSamples (next.data (), 2);
    std::array<float, juzi::VisualisationBuffer::capacity> output{};
    ASSERT_EQ (queue.popSamples (output.data (), static_cast<int> (output.size ())),
               juzi::VisualisationBuffer::capacity - 1);
    EXPECT_TRUE (std::equal (output.begin (), output.end () - 1, samples.begin ()));
    EXPECT_EQ (queue.popSamples (output.data (), static_cast<int> (output.size ())), 0);
    queue.pushSamples (next.data (), 2);
    EXPECT_EQ (queue.popSamples (output.data (), static_cast<int> (output.size ())), 2);
    EXPECT_EQ (output[0], next[0]);
    EXPECT_EQ (output[1], next[1]);
}

TEST (PluginProcessorTest, ProvidesOutputAndLfoSamplesWithoutAnEditor)
{
    juzi::PluginProcessor processor;
    constexpr int blockSize = 128;
    processor.prepareToPlay (48000.0, blockSize);
    juce::AudioBuffer<float> audio (2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 69, 1.0f), 0);
    processor.processBlock (audio, midi);

    std::array<float, blockSize> samples{};
    juzi::PluginProcessor otherProcessor;
    EXPECT_EQ (otherProcessor.oscDisplaySamples.popSamples (samples.data (), blockSize), 0);
    for (size_t l = 0; l < juzi::numLfos; ++l)
        EXPECT_EQ (otherProcessor.lfoDisplaySamples[l].popSamples (samples.data (), blockSize), 0);

    ASSERT_EQ (processor.oscDisplaySamples.popSamples (samples.data (), blockSize), blockSize);
    EXPECT_TRUE (std::equal (samples.begin (), samples.end (), audio.getReadPointer (0)));
    EXPECT_TRUE (
        std::any_of (samples.begin (), samples.end (), [] (float sample) { return std::abs (sample) > 1.0e-6f; }));
    EXPECT_EQ (processor.oscDisplaySamples.popSamples (samples.data (), blockSize), 0);

    for (size_t l = 0; l < juzi::numLfos; ++l)
    {
        juzi::Oscillator expected;
        expected.setSampleRate (48000.0);
        expected.reset ();
        expected.setShape (static_cast<juzi::WaveShape> (processor.parameters.lfos[l].shape->getIndex ()));
        expected.setFrequency (processor.parameters.lfos[l].rate->get ());
        ASSERT_EQ (processor.lfoDisplaySamples[l].popSamples (samples.data (), blockSize), blockSize);
        for (const auto sample : samples)
            EXPECT_FLOAT_EQ (sample, expected.getNextSample ());
        EXPECT_EQ (processor.lfoDisplaySamples[l].popSamples (samples.data (), blockSize), 0);
    }
}

TEST (PluginProcessorTest, PreservesLfoSamplesBetweenDisplayUpdatesAtHighSampleRates)
{
    juzi::PluginProcessor processor;
    constexpr double sampleRate = 192000.0;
    constexpr int blockSize = 256;
    constexpr int blocksPerUpdate = 25;
    constexpr int samplesPerUpdate = blockSize * blocksPerUpdate;
    processor.prepareToPlay (sampleRate, blockSize);
    juce::AudioBuffer<float> audio (2, blockSize);
    juce::MidiBuffer midi;

    std::array<juzi::Oscillator, juzi::numLfos> expected;
    for (size_t l = 0; l < juzi::numLfos; ++l)
    {
        expected[l].setSampleRate (sampleRate);
        expected[l].reset ();
        expected[l].setShape (static_cast<juzi::WaveShape> (processor.parameters.lfos[l].shape->getIndex ()));
        expected[l].setFrequency (processor.parameters.lfos[l].rate->get ());
    }

    std::array<float, samplesPerUpdate> samples{};
    for (int update = 0; update < 3; ++update)
    {
        for (int block = 0; block < blocksPerUpdate; ++block)
            processor.processBlock (audio, midi);

        for (size_t l = 0; l < juzi::numLfos; ++l)
        {
            ASSERT_EQ (processor.lfoDisplaySamples[l].popSamples (samples.data (), samplesPerUpdate), samplesPerUpdate);
            for (const auto sample : samples)
                EXPECT_FLOAT_EQ (sample, expected[l].getNextSample ());
            EXPECT_EQ (processor.lfoDisplaySamples[l].popSamples (samples.data (), samplesPerUpdate), 0);
        }
    }
}
