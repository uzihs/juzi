#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "JuziLookAndFeel.h"

namespace juzi
{

class WaveformDisplay : public juce::Component, private juce::Timer
{
public:
    // Ring buffer large enough to hold ~90ms at 44100Hz
    static constexpr int ringBufferSize = 4096;
    // Number of samples drawn per frame — ~11ms, shows 1–5 cycles for typical notes
    static constexpr int displaySamples = 512;

    WaveformDisplay () { startTimerHz (30); }
    ~WaveformDisplay () override { stopTimer (); }

    // Called on the message thread after draining the processor's sample queue.
    void pushSamples (const float* data, int numSamples)
    {
        // The split into two regions handles the circular buffer wrap — e.g., if the write position is near the end of
        // the buffer, part of the data goes at the end (start1) and the rest wraps to the beginning (start2).
        int start1, size1, start2, size2;
        fifo.prepareToWrite (numSamples, start1, size1, start2, size2);
        if (size1 > 0)
            std::copy (data, data + size1, ringBuffer.data () + static_cast<size_t> (start1));
        if (size2 > 0)
            std::copy (data + size1, data + size1 + size2, ringBuffer.data () + static_cast<size_t> (start2));
        fifo.finishedWrite (size1 + size2);
    }

private:
    void timerCallback () override { repaint (); }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds ().toFloat ();

        g.setColour (JuziLookAndFeel::bgInset);
        g.fillRoundedRectangle (bounds, 6.0f);

        for (int i = 1; i < 4; ++i)
        {
            const auto fraction = static_cast<float> (i) / 4.0f;
            g.setColour (i == 2 ? JuziLookAndFeel::controlOutline : JuziLookAndFeel::gridLine);
            g.drawHorizontalLine (juce::roundToInt (bounds.getY () + fraction * bounds.getHeight ()), bounds.getX (),
                                  bounds.getRight ());
            g.setColour (JuziLookAndFeel::gridLine);
            g.drawVerticalLine (juce::roundToInt (bounds.getX () + fraction * bounds.getWidth ()), bounds.getY (),
                                bounds.getBottom ());
        }

        bounds.reduce (6.0f, 4.0f);

        // Drain all available samples into workBuffer, keeping the most recent
        const int available = fifo.getNumReady ();
        if (available < displaySamples)
            return;

        int start1, size1, start2, size2;
        fifo.prepareToRead (available, start1, size1, start2, size2);
        int offset = 0;
        for (int i = 0; i < size1; ++i)
            workBuffer[static_cast<size_t> (offset++)] = ringBuffer[static_cast<size_t> (start1 + i)];
        for (int i = 0; i < size2; ++i)
            workBuffer[static_cast<size_t> (offset++)] = ringBuffer[static_cast<size_t> (start2 + i)];
        fifo.finishedRead (size1 + size2);

        if (offset < displaySamples)
            return;

        // Rising zero-crossing trigger for a stable picture (like trigger on an oscilloscope).
        // Start searching from the most recent sample and go backwards until we find a crossing or
        // reach the limit of our buffer.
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
        const float w = bounds.getWidth ();
        const float h = bounds.getHeight ();
        juce::Path path;
        for (int i = 0; i < displaySamples; ++i)
        {
            float x = bounds.getX () + static_cast<float> (i) / static_cast<float> (displaySamples - 1) * w;
            float y = bounds.getCentreY () - workBuffer[static_cast<size_t> (triggerPos + i)] * h * 0.4f;
            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }

        g.setColour (JuziLookAndFeel::accentBright);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // The lock-free index manager (juce::AbstractFifo). It tracks read/write positions but holds no
    // data itself. It separates samples pending display from samples consumed by paint.
    juce::AbstractFifo fifo{ringBufferSize};

    // The message thread writes into this buffer via pushSamples and reads it in paint.
    std::array<float, ringBufferSize> ringBuffer{};

    // A private scratch buffer used only by the UI thread in paint. It linearizes the data read
    // from the ring buffer (which may wrap around) into a contiguous array, making the zero-crossing
    // search and drawing loop straightforward.
    std::array<float, ringBufferSize> workBuffer{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformDisplay)
};

} // namespace juzi
