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

bool imagesMatch (const juce::Image& a, const juce::Image& b)
{
    if (a.getBounds () != b.getBounds ())
        return false;

    for (int y = 0; y < a.getHeight (); ++y)
        for (int x = 0; x < a.getWidth (); ++x)
            if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                return false;

    return true;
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
    EXPECT_GT (countNear (image, juzi::JuziLookAndFeel::envColour, expectedPlateau), 10);
    EXPECT_EQ (countNear (image, juzi::JuziLookAndFeel::envColour, wrongHeight), 0);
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

TEST_F (EditorTestFixture, LfoPhaseMarkersUpdateOnlyOnTheMessageThread)
{
    setPlainParameter (*processor, "lfoRate1", 20.0f);
    setPlainParameter (*processor, "lfoRate2", 5.0f);
    std::array<juce::Image, juzi::numLfos> before;
    for (size_t l = 0; l < before.size (); ++l)
        before[l] = ui::snapshot (juzi::PluginEditorTestAccess::lfos (*editor)[l].display);

    juce::AudioBuffer<float> audio (2, 2048);
    juce::MidiBuffer midi;
    processor->processBlock (audio, midi);

    for (size_t l = 0; l < before.size (); ++l)
    {
        EXPECT_GT (processor->lfoDisplayPhase[l].load (), 0.0f);
        EXPECT_TRUE (imagesMatch (before[l], ui::snapshot (juzi::PluginEditorTestAccess::lfos (*editor)[l].display)));
    }

    juzi::PluginEditorTestAccess::updateVisualisers (*editor);
    for (size_t l = 0; l < before.size (); ++l)
        EXPECT_FALSE (imagesMatch (before[l], ui::snapshot (juzi::PluginEditorTestAccess::lfos (*editor)[l].display)));
}

TEST (DisplayComponents, WavePreviewMarksThePhaseAndDimsWhenSilent)
{
    juzi::WaveShapePreview preview (1.0);
    preview.setSize (120, 40);
    preview.setColour (juzi::JuziLookAndFeel::lfoColour);
    preview.setShape (juzi::WaveShape::Square);
    const auto colour = juzi::JuziLookAndFeel::lfoColour;

    const auto lit = ui::snapshot (preview);
    EXPECT_GT (ui::countPixelsNear (lit, colour, 20), 100);

    // A square wave is high for the first half cycle: the marker dot sits in the top half.
    preview.setPhase (0.25f);
    const auto marked = ui::snapshot (preview);
    const auto dotArea = juce::Rectangle<int> (34, 0, 12, 14);
    EXPECT_GT (ui::countPixelsNear (marked, colour, 20, dotArea), ui::countPixelsNear (lit, colour, 20, dotArea));

    preview.setPhase (std::nullopt);
    preview.setDimmed (true);
    EXPECT_EQ (ui::countPixelsNear (ui::snapshot (preview), colour, 20), 0);
}
