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
    juzi::WaveformDisplay display;
    display.setSize (240, 100);
    std::array<float, juzi::WaveformDisplay::displaySamples - 1> tooFew{};
    tooFew.fill (0.5f);
    display.pushSamples (tooFew.data (), static_cast<int> (tooFew.size ()));

    const auto empty = ui::snapshot (display);
    EXPECT_EQ (ui::countPixelsNear (empty, juzi::JuziLookAndFeel::accentBright, 0), 0);

    std::array<float, juzi::WaveformDisplay::displaySamples> enough{};
    for (size_t i = 0; i < enough.size (); ++i)
        enough[i] =
            static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * static_cast<double> (i) / 64.0));
    display.pushSamples (enough.data (), static_cast<int> (enough.size ()));
    const auto withTrace = ui::snapshot (display);
    EXPECT_GT (ui::countPixelsNear (withTrace, juzi::JuziLookAndFeel::accentBright, 20), 20);
}

TEST_F (EditorTestFixture, OscilloscopeReceivesTheProcessorOutputEndToEnd)
{
    juce::AudioBuffer<float> audio (2, 1024);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 69, 1.0f), 0);
    processor->processBlock (audio, midi);

    const auto beforeUpdate = ui::snapshot (juzi::PluginEditorTestAccess::oscilloscope (*editor));
    EXPECT_EQ (ui::countPixelsNear (beforeUpdate, juzi::JuziLookAndFeel::accentBright, 20), 0);
    juzi::PluginEditorTestAccess::updateVisualisers (*editor);
    const auto image = ui::snapshot (juzi::PluginEditorTestAccess::oscilloscope (*editor));
    EXPECT_GT (ui::countPixelsNear (image, juzi::JuziLookAndFeel::accentBright, 20), 0);
}

TEST_F (EditorTestFixture, TimerPullsScopeAndLfoSamplesFromTheProcessor)
{
    juce::AudioBuffer<float> audio (2, 1024);
    juce::MidiBuffer midi;
    processor->processBlock (audio, midi);
    ui::pumpMessages (100);

    std::array<float, 1024> samples{};
    EXPECT_EQ (processor->oscDisplaySamples.popSamples (samples.data (), 1024), 0);
    for (auto& lfo : processor->lfoDisplaySamples)
        EXPECT_EQ (lfo.popSamples (samples.data (), 1024), 0);
}

TEST_F (EditorTestFixture, LfoDisplaysUpdateOnlyOnTheMessageThread)
{
    setPlainParameter (*processor, "lfoRate1", 20.0f);
    setPlainParameter (*processor, "lfoRate2", 20.0f);
    std::array<juce::Image, juzi::numLfos> before;
    for (size_t l = 0; l < before.size (); ++l)
    {
        juzi::PluginEditorTestAccess::lfos (*editor)[l].visualiser.setBufferSize (16);
        before[l] = ui::snapshot (juzi::PluginEditorTestAccess::lfos (*editor)[l].visualiser);
    }

    juce::AudioBuffer<float> audio (2, 2048);
    juce::MidiBuffer midi;
    processor->processBlock (audio, midi);

    for (size_t l = 0; l < before.size (); ++l)
        EXPECT_EQ (ui::countPixelsNear (before[l], juzi::JuziLookAndFeel::highlight, 20),
                   ui::countPixelsNear (ui::snapshot (juzi::PluginEditorTestAccess::lfos (*editor)[l].visualiser),
                                        juzi::JuziLookAndFeel::highlight, 20));

    juzi::PluginEditorTestAccess::updateVisualisers (*editor);
    for (size_t l = 0; l < before.size (); ++l)
    {
        auto& display = juzi::PluginEditorTestAccess::lfos (*editor)[l].visualiser;
        // AudioVisualiserComponent transfers pending levels into its painted history on its timer.
        ui::pumpMessages (50);
        const auto after = ui::snapshot (display);
        EXPECT_GT (ui::countPixelsNear (after, juzi::JuziLookAndFeel::highlight, 20),
                   ui::countPixelsNear (before[l], juzi::JuziLookAndFeel::highlight, 20));
    }
}
