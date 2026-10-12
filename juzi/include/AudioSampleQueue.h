#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <span>

namespace juzi
{

// One audio-thread producer and one message-thread consumer. Full queues drop new samples.
class AudioSampleQueue
{
public:
    // Allow more than two 30 Hz display intervals at 192 kHz.
    static constexpr int capacity = 16384;
    AudioSampleQueue () = default;

    void push (std::span<const float> samples)
    {
        const auto count = static_cast<int> (std::min (samples.size (), static_cast<size_t> (capacity)));
        int start1, size1, start2, size2;
        fifo.prepareToWrite (count, start1, size1, start2, size2);
        if (size1 > 0)
            std::copy_n (samples.data (), size1, data.data () + start1);
        if (size2 > 0)
            std::copy_n (samples.data () + size1, size2, data.data () + start2);
        fifo.finishedWrite (size1 + size2);
    }

    int read (std::span<float> destination)
    {
        const auto count = static_cast<int> (std::min (destination.size (), static_cast<size_t> (capacity)));
        int start1, size1, start2, size2;
        fifo.prepareToRead (count, start1, size1, start2, size2);
        if (size1 > 0)
            std::copy_n (data.data () + start1, size1, destination.data ());
        if (size2 > 0)
            std::copy_n (data.data () + start2, size2, destination.data () + size1);
        fifo.finishedRead (size1 + size2);
        return size1 + size2;
    }

private:
    juce::AbstractFifo fifo{capacity};
    std::array<float, capacity> data{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSampleQueue)
};

} // namespace juzi
