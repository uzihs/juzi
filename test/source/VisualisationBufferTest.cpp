#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AllocationCounter.h"

#include <array>
#include <thread>
#include <vector>

TEST (VisualisationBuffer, DropsOverflowWithoutOverwritingUnreadSamples)
{
    juzi::VisualisationBuffer buffer;
    std::array<float, juzi::VisualisationBuffer::capacity * 2> input{};
    for (size_t i = 0; i < input.size (); ++i)
        input[i] = static_cast<float> (i);

    std::array<float, juzi::VisualisationBuffer::capacity> output{};
    EXPECT_EQ (buffer.popSamples (output.data (), static_cast<int> (output.size ())), 0);
    EXPECT_EQ (buffer.pushSamples (input.data (), static_cast<int> (input.size ())), buffer.capacity - 1);
    EXPECT_EQ (buffer.pushSamples (input.data (), 1), 0);
    ASSERT_EQ (buffer.popSamples (output.data (), static_cast<int> (output.size ())), buffer.capacity - 1);
    for (int i = 0; i < buffer.capacity - 1; ++i)
        EXPECT_EQ (output[static_cast<size_t> (i)], input[static_cast<size_t> (i)]);

    EXPECT_EQ (buffer.pushSamples (input.data (), 0), 0);
    EXPECT_EQ (buffer.popSamples (output.data (), 0), 0);
    EXPECT_EQ (buffer.pushSamples (input.data (), 100), 100);
    EXPECT_EQ (buffer.popSamples (output.data (), 100), 100);
    for (size_t i = 0; i < 100; ++i)
        EXPECT_EQ (output[i], input[i]);
}

TEST (VisualisationBuffer, ConcurrentProducerAndConsumerPreserveSampleOrderAcrossWraps)
{
    juzi::VisualisationBuffer buffer;
    constexpr int sampleCount = 100000;
    std::vector<float> received;
    received.reserve (sampleCount);

    std::thread producer (
        [&buffer]
        {
            std::array<float, 127> input{};
            for (int sent = 0; sent < sampleCount;)
            {
                const auto count = std::min (static_cast<int> (input.size ()), sampleCount - sent);
                for (int i = 0; i < count; ++i)
                    input[static_cast<size_t> (i)] = static_cast<float> (sent + i);
                sent += buffer.pushSamples (input.data (), count);
                std::this_thread::yield ();
            }
        });

    std::array<float, 93> output{};
    while (received.size () < sampleCount)
    {
        const auto count = buffer.popSamples (output.data (), static_cast<int> (output.size ()));
        received.insert (received.end (), output.begin (), output.begin () + count);
        std::this_thread::yield ();
    }
    producer.join ();

    for (size_t i = 0; i < received.size (); ++i)
        EXPECT_EQ (received[i], static_cast<float> (i));
}

TEST (VisualisationBuffer, PushAndPopDoNotAllocate)
{
    using juzi::test::ScopedAllocationCounter;
    if (!ScopedAllocationCounter::isSupported ())
        GTEST_SKIP () << "allocation counting is not available in sanitizer builds";

    juzi::VisualisationBuffer buffer;
    std::array<float, juzi::VisualisationBuffer::capacity * 2> samples{};
    const ScopedAllocationCounter counter;
    for (int i = 0; i < 10; ++i)
    {
        buffer.pushSamples (samples.data (), static_cast<int> (samples.size ()));
        buffer.pushSamples (samples.data (), static_cast<int> (samples.size ()));
        buffer.popSamples (samples.data (), static_cast<int> (samples.size ()));
    }
    EXPECT_EQ (counter.getNumAllocations (), 0u);
    EXPECT_EQ (counter.getNumDeallocations (), 0u);
}
