#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>
#include <array>

namespace juzi
{

class VisualiserSampleBuffer
{
public:
    // One audio-thread producer and one message-thread consumer; writes are dropped when full.
    static constexpr int capacity = 4096;

    VisualiserSampleBuffer () = default;

    void pushSamples (const float* source, int numSamples)
    {
        jassert (source != nullptr || numSamples <= 0);

        if (source == nullptr || numSamples <= 0)
            return;

        int start1, size1, start2, size2;
        fifo.prepareToWrite (std::min (numSamples, capacity), start1, size1, start2, size2);
        const auto samplesToWrite = size1 + size2;

        if (size1 > 0)
            std::copy_n (source, size1, samples.data () + start1);
        if (size2 > 0)
            std::copy_n (source + size1, size2, samples.data () + start2);

        fifo.finishedWrite (samplesToWrite);
    }

    int readSamples (float* destination, int maxNumSamples)
    {
        jassert (destination != nullptr || maxNumSamples <= 0);

        if (destination == nullptr || maxNumSamples <= 0)
            return 0;

        int start1, size1, start2, size2;
        fifo.prepareToRead (std::min (maxNumSamples, fifo.getNumReady ()), start1, size1, start2, size2);
        const auto samplesToRead = size1 + size2;

        if (size1 > 0)
            std::copy_n (samples.data () + start1, size1, destination);
        if (size2 > 0)
            std::copy_n (samples.data () + start2, size2, destination + size1);

        fifo.finishedRead (samplesToRead);
        return samplesToRead;
    }

private:
    juce::AbstractFifo fifo{capacity};
    std::array<float, capacity> samples{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualiserSampleBuffer)
};

} // namespace juzi
