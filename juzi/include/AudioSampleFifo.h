#pragma once

#include <algorithm>
#include <array>
#include <juce_audio_basics/juce_audio_basics.h>

namespace juzi
{

// Bounded single-producer/single-consumer transport from the audio callback to the editor.
class AudioSampleFifo final
{
public:
    static constexpr int capacity = 4096;

    void push (const float* source, int numSamples) noexcept
    {
        if (source == nullptr || numSamples <= 0)
            return;

        int start1, size1, start2, size2;
        fifo.prepareToWrite (numSamples, start1, size1, start2, size2);
        std::copy_n (source, size1, samples.data () + start1);
        std::copy_n (source + size1, size2, samples.data () + start2);
        fifo.finishedWrite (size1 + size2);
    }

    int pop (float* destination, int maxSamples) noexcept
    {
        if (destination == nullptr || maxSamples <= 0)
            return 0;

        int start1, size1, start2, size2;
        fifo.prepareToRead (maxSamples, start1, size1, start2, size2);
        std::copy_n (samples.data () + start1, size1, destination);
        std::copy_n (samples.data () + start2, size2, destination + size1);
        fifo.finishedRead (size1 + size2);
        return size1 + size2;
    }

private:
    juce::AbstractFifo fifo{capacity};
    std::array<float, capacity> samples{};
};

} // namespace juzi
