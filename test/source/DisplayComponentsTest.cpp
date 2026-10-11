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
}

TEST (DisplayComponents, AdsrDisplaySustainPlateauIsAtTheRequestedHeight)
{
    juzi::AdsrDisplay display;
    display.setSize (200, 80);
    display.setParameters (0.2f, 0.2f, 0.25f, 0.2f);
    const auto image = ui::snapshot (display);
    const juce::Rectangle<int> expectedPlateau { 105, 54, 40, 7 };
    const juce::Rectangle<int> wrongHeight { 105, 34, 40, 7 };
    EXPECT_GT (countNear (image, juzi::JuziLookAndFeel::highlight, expectedPlateau), 10);
    EXPECT_EQ (countNear (image, juzi::JuziLookAndFeel::highlight, wrongHeight), 0);
}

TEST (DisplayComponents, OscilloscopeDoesNotDrawTraceUntilItHasEnoughSamples)
{
    juzi::WaveformDisplay display;
    display.setSize (240, 100);
    std::array<float, juzi::WaveformDisplay::displaySamples - 1> tooFew {};
    tooFew.fill (0.5f);
    display.pushSamples (tooFew.data(), static_cast<int> (tooFew.size()));

    const auto empty = ui::snapshot (display);
    EXPECT_EQ (ui::countPixelsNear (empty, juzi::JuziLookAndFeel::accentBright, 0), 0);

    std::array<float, juzi::WaveformDisplay::displaySamples> enough {};
    for (size_t i = 0; i < enough.size(); ++i)
        enough[i] = static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * static_cast<double> (i) / 64.0));
    display.pushSamples (enough.data(), static_cast<int> (enough.size()));
    const auto withTrace = ui::snapshot (display);
    EXPECT_GT (ui::countPixelsNear (withTrace, juzi::JuziLookAndFeel::accentBright, 20), 20);
}

TEST_F (EditorTestFixture, ProcessorFeedsTheLfoVisualisers)
{
    auto& lfos = juzi::PluginEditorTestAccess::lfos (*editor);
    ASSERT_NE (processor->lfoVisualisers[0].load(), nullptr);
    ASSERT_NE (processor->lfoVisualisers[1].load(), nullptr);
    processor->apvts.getParameter ("lfoDepth1")->setValueNotifyingHost (1.0f);
    processor->apvts.getParameter ("lfoDepth2")->setValueNotifyingHost (1.0f);
    processor->apvts.getParameter ("lfoRate1")->setValueNotifyingHost (1.0f);
    processor->apvts.getParameter ("lfoRate2")->setValueNotifyingHost (1.0f);

    juce::AudioBuffer<float> audio (2, 1024);
    juce::MidiBuffer midi;
    for (int block = 0; block < 64; ++block)
    {
        processor->processBlock (audio, midi);
        ui::pumpMessages (20);
    }

    for (auto& lfo : lfos)
    {
        const auto image = ui::snapshot (lfo.visualiser);
        EXPECT_GT (ui::countPixelsNear (image, juzi::JuziLookAndFeel::highlight, 30), 0);
    }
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
