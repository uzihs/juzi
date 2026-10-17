#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>

namespace juzi
{

// Single audio-thread producer, single message-thread consumer. Full queues drop new samples.
class VisualisationBuffer
{
public:
    // Allow more than two 30 Hz display intervals at 192 kHz.
    static constexpr int capacity = 16384;
    VisualisationBuffer () = default;

    int pushSamples (const float* data, int numSamples) noexcept
    {
        int start1, size1, start2, size2;
        fifo.prepareToWrite (numSamples, start1, size1, start2, size2);
        std::copy_n (data, size1, samples.data () + static_cast<size_t> (start1));
        std::copy_n (data + size1, size2, samples.data () + static_cast<size_t> (start2));
        fifo.finishedWrite (size1 + size2);
        return size1 + size2;
    }

    int popSamples (float* destination, int maxSamples) noexcept
    {
        int start1, size1, start2, size2;
        fifo.prepareToRead (maxSamples, start1, size1, start2, size2);
        std::copy_n (samples.data () + static_cast<size_t> (start1), size1, destination);
        std::copy_n (samples.data () + static_cast<size_t> (start2), size2, destination + size1);
        fifo.finishedRead (size1 + size2);
        return size1 + size2;
    }

private:
    juce::AbstractFifo fifo{capacity};
    std::array<float, capacity> samples{};

    JUCE_DECLARE_NON_COPYABLE (VisualisationBuffer)
    JUCE_DECLARE_NON_MOVEABLE (VisualisationBuffer)
};

} // namespace juzi
