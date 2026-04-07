#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "JuziLookAndFeel.h"

namespace juzi
{

class WaveformDisplay : public juce::Component, private juce::Timer
{
public:
    // Ring buffer large enough to hold ~90ms at 44100Hz
    static constexpr int ringBufferSize  = 4096;
    // Number of samples drawn per frame — ~11ms, shows 1–5 cycles for typical notes
    static constexpr int displaySamples  = 512;

    WaveformDisplay() { startTimerHz (30); }
    ~WaveformDisplay() override { stopTimer(); }

    // Lock-free push from audio thread
    void pushSamples (const float* data, int numSamples)
    {
        int start1, size1, start2, size2;
        fifo.prepareToWrite (numSamples, start1, size1, start2, size2);
        if (size1 > 0) std::copy (data, data + size1, ringBuffer.data() + static_cast<size_t> (start1));
        if (size2 > 0) std::copy (data + size1, data + size1 + size2, ringBuffer.data() + static_cast<size_t> (start2));
        fifo.finishedWrite (size1 + size2);
    }

private:
    void timerCallback() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (2.0f);

        g.setColour (JuziLookAndFeel::bgPanel);
        g.fillRoundedRectangle (bounds, 3.0f);
        g.setColour (JuziLookAndFeel::divider);
        g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

        // Drain all available samples into workBuffer, keeping the most recent
        const int available = fifo.getNumReady();
        if (available < displaySamples)
            return;

        // Drop oldest samples if we have more than the work buffer can hold
        const int toDrop = juce::jmax (0, available - ringBufferSize);
        if (toDrop > 0)
        {
            int s1, sz1, s2, sz2;
            fifo.prepareToRead (toDrop, s1, sz1, s2, sz2);
            fifo.finishedRead (sz1 + sz2);
        }

        int start1, size1, start2, size2;
        const int toRead = fifo.getNumReady();
        fifo.prepareToRead (toRead, start1, size1, start2, size2);
        int offset = 0;
        for (int i = 0; i < size1; ++i) workBuffer[static_cast<size_t> (offset++)] = ringBuffer[static_cast<size_t> (start1 + i)];
        for (int i = 0; i < size2; ++i) workBuffer[static_cast<size_t> (offset++)] = ringBuffer[static_cast<size_t> (start2 + i)];
        fifo.finishedRead (size1 + size2);

        if (offset < displaySamples)
            return;

        // Rising zero-crossing trigger for a stable picture
        int triggerPos = 0;
        const int searchEnd = offset - displaySamples;
        for (int i = 1; i < searchEnd; ++i)
        {
            if (workBuffer[static_cast<size_t> (i - 1)] <= 0.0f && workBuffer[static_cast<size_t> (i)] > 0.0f)
            {
                triggerPos = i;
                break;
            }
        }

        if (triggerPos + displaySamples > offset)
            return;

        // Draw
        const float w = bounds.getWidth();
        const float h = bounds.getHeight();
        juce::Path path;
        for (int i = 0; i < displaySamples; ++i)
        {
            float x = bounds.getX() + static_cast<float> (i) / static_cast<float> (displaySamples - 1) * w;
            float y = bounds.getCentreY() - workBuffer[static_cast<size_t> (triggerPos + i)] * h * 0.4f;
            if (i == 0) path.startNewSubPath (x, y);
            else        path.lineTo (x, y);
        }

        g.setColour (JuziLookAndFeel::accentBright);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    juce::AbstractFifo fifo { ringBufferSize };
    std::array<float, ringBufferSize> ringBuffer {};
    std::array<float, ringBufferSize> workBuffer {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformDisplay)
};

} // namespace juzi
