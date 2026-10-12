#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/EditorTestFixture.h"
#include "helpers/PluginEditorTestAccess.h"
#include "helpers/UiDriver.h"

#include <array>
#include <cmath>

namespace
{
using namespace juzi::test;

int countNear (const juce::Image& image, juce::Colour colour, juce::Rectangle<int> region)
{
    return ui::countPixelsNear (image, colour, 40, region);
}
} // namespace

TEST (DisplayComponents, AdsrDisplaySustainPlateauIsAtTheRequestedHeight)
{
    juzi::AdsrDisplay display;
    display.setSize (200, 80);
    display.setParameters (0.2f, 0.2f, 0.25f, 0.2f);
    const auto image = ui::snapshot (display);
    const juce::Rectangle<int> expectedPlateau{105, 52, 35, 5};
    const juce::Rectangle<int> wrongHeight{105, 34, 35, 7};
    EXPECT_GT (countNear (image, juzi::JuziLookAndFeel::highlight, expectedPlateau), 10);
    EXPECT_EQ (countNear (image, juzi::JuziLookAndFeel::highlight, wrongHeight), 0);
}

TEST (DisplayComponents, OscilloscopeDoesNotDrawTraceUntilItHasEnoughSamples)
{
    juzi::VisualiserSampleBuffer samples;
    juzi::WaveformDisplay display;
    display.setSampleSource (samples);
    display.setSize (240, 100);
    std::array<float, juzi::WaveformDisplay::displaySamples - 1> tooFew{};
    tooFew.fill (0.5f);
    samples.pushSamples (tooFew.data (), static_cast<int> (tooFew.size ()));

    const auto empty = ui::snapshot (display);
    EXPECT_EQ (ui::countPixelsNear (empty, juzi::JuziLookAndFeel::accentBright, 0), 0);

    std::array<float, juzi::WaveformDisplay::displaySamples> enough{};
    for (size_t i = 0; i < enough.size (); ++i)
        enough[i] =
            static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * static_cast<double> (i) / 64.0));
    samples.pushSamples (enough.data (), static_cast<int> (enough.size ()));
    const auto withTrace = ui::snapshot (display);
    EXPECT_GT (ui::countPixelsNear (withTrace, juzi::JuziLookAndFeel::accentBright, 20), 20);
}

TEST (DisplayComponents, VisualiserSampleBufferTransfersSamples)
{
    juzi::VisualiserSampleBuffer samples;
    std::array<float, 8> input{0.0f, 0.25f, -0.5f, 1.0f, -1.0f, 0.75f, 0.5f, -0.25f};
    std::array<float, 8> output{};

    samples.pushSamples (input.data (), static_cast<int> (input.size ()));

    EXPECT_EQ (samples.readSamples (output.data (), static_cast<int> (output.size ())), 8);
    EXPECT_EQ (output, input);
}

TEST (DisplayComponents, VisualiserSampleBufferBoundsOversizedWrites)
{
    juzi::VisualiserSampleBuffer samples;
    std::array<float, juzi::VisualiserSampleBuffer::capacity + 1> input{};
    std::array<float, juzi::VisualiserSampleBuffer::capacity> output{};

    samples.pushSamples (input.data (), static_cast<int> (input.size ()));

    EXPECT_EQ (samples.readSamples (output.data (), static_cast<int> (output.size ())),
               juzi::VisualiserSampleBuffer::capacity - 1);
}

TEST_F (EditorTestFixture, OscilloscopeReceivesTheProcessorOutputEndToEnd)
{
    juce::AudioBuffer<float> audio (2, 1024);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 69, 1.0f), 0);
    processor->processBlock (audio, midi);

    const auto image = ui::snapshot (juzi::PluginEditorTestAccess::oscilloscope (*editor));
    EXPECT_GT (ui::countPixelsNear (image, juzi::JuziLookAndFeel::accentBright, 20), 0);
}

TEST_F (EditorTestFixture, LfoDisplayReceivesProcessorSamplesOnTheGuiThread)
{
    setPlainParameter (*processor, "lfoRate1", 20.0f);
    juce::AudioBuffer<float> audio (2, juzi::VisualiserSampleBuffer::capacity);
    juce::MidiBuffer midi;
    processor->processBlock (audio, midi);

    const auto image = ui::snapshot (juzi::PluginEditorTestAccess::lfos (*editor)[0].visualiser);
    EXPECT_GT (ui::countPixelsNear (image, juzi::JuziLookAndFeel::highlight, 20), 20);
}
