#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "JuziLookAndFeel.h"
#include "VisualiserSampleBuffer.h"

namespace juzi
{

class WaveformDisplay : public juce::Component, private juce::Timer
{
public:
    static constexpr int ringBufferSize = VisualiserSampleBuffer::capacity;
    // Number of samples drawn per frame — ~11ms, shows 1–5 cycles for typical notes
    static constexpr int displaySamples = 512;

    WaveformDisplay () = default;
    ~WaveformDisplay () override { stopTimer (); }

    void setColours (juce::Colour background, juce::Colour trace)
    {
        backgroundColour = background;
        traceColour = trace;
    }

    void setSampleSource (VisualiserSampleBuffer& source)
    {
        jassert (sampleSource == nullptr);
        sampleSource = &source;
        startTimerHz (30);
    }

private:
    void timerCallback () override { repaint (); }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds ().toFloat ().reduced (2.0f);

        g.setColour (backgroundColour);
        g.fillRoundedRectangle (bounds, 3.0f);
        g.setColour (JuziLookAndFeel::divider);
        g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

        // Read queued samples into the paint-thread work buffer.
        if (sampleSource == nullptr)
            return;

        const int available = sampleSource->readSamples (workBuffer.data (), ringBufferSize);
        if (available < displaySamples)
            return;

        // Rising zero-crossing trigger for a stable picture (like trigger on an oscilloscope).
        // Start searching from the most recent sample and go backwards until we find a crossing or
        // reach the limit of our buffer.
        int triggerPos = 0;
        const int searchEnd = available - displaySamples;
        for (int i = 1; i < searchEnd; ++i)
        {
            if (workBuffer[static_cast<size_t> (i - 1)] <= 0.0f && workBuffer[static_cast<size_t> (i)] > 0.0f)
            {
                triggerPos = i;
                break;
            }
        }

        if (triggerPos + displaySamples > available)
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

        g.setColour (traceColour);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    VisualiserSampleBuffer* sampleSource = nullptr;
    juce::Colour backgroundColour = JuziLookAndFeel::bgPanel;
    juce::Colour traceColour = JuziLookAndFeel::accentBright;

    // A private scratch buffer used only by the UI thread in paint. It linearizes the data read
    // from the sample source into a contiguous array, making the zero-crossing search and drawing loop
    // straightforward.
    std::array<float, ringBufferSize> workBuffer{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformDisplay)
};

} // namespace juzi
