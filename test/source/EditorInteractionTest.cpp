#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/EditorTestFixture.h"

#include <array>

namespace
{
using namespace juzi::test;
using juzi::PluginEditorTestAccess;
} // namespace

TEST_F (EditorTestFixture, KnobAndLinearGesturesChangeTheirParameters)
{
    ui::Mouse mouse (*editor);
    auto& cutoff = PluginEditorTestAccess::cutoffSlider (*editor);
    auto* cutoffParameter = processor->apvts.getParameter ("cutoff");
    const auto cutoffTarget = cutoffParameter->getNormalisableRange ().convertFrom0to1 (0.72f);
    ASSERT_TRUE (ui::moveSliderTo (mouse, cutoff, cutoffTarget));
    EXPECT_NEAR (getPlainParameter (*processor, "cutoff"), cutoff.getValue (), 1.0f);

    auto& noise = PluginEditorTestAccess::noiseSlider (*editor);
    auto* noiseParameter = processor->apvts.getParameter ("noiseLevel");
    const auto noiseTarget = noiseParameter->getNormalisableRange ().convertFrom0to1 (0.6f);
    ASSERT_TRUE (ui::moveSliderTo (mouse, noise, noiseTarget));
    EXPECT_NEAR (getPlainParameter (*processor, "noiseLevel"), noise.getValue (), 0.01f);
}

TEST_F (EditorTestFixture, DoubleClickRestoresTheParameterDefault)
{
    auto& cutoff = PluginEditorTestAccess::cutoffSlider (*editor);
    ui::Mouse mouse (*editor);
    ASSERT_TRUE (ui::moveSliderTo (mouse, cutoff, 15000.0));
    ASSERT_NE (cutoff.getValue (), cutoff.getMinimum ());

    ASSERT_TRUE (mouse.doubleClick (cutoff, ui::getSliderGrabPoint (cutoff)));
    auto* parameter = processor->apvts.getParameter ("cutoff");
    EXPECT_NEAR (cutoff.getValue (), parameter->convertFrom0to1 (parameter->getDefaultValue ()), 1.0f);
}

TEST_F (EditorTestFixture, RadioButtonsSelectOscillatorShapeAndFilterType)
{
    ui::Mouse mouse (*editor);
    auto& osc = PluginEditorTestAccess::oscillators (*editor)[0].shapeButtons;
    ASSERT_TRUE (mouse.click (osc[static_cast<size_t> (juzi::WaveShape::Triangle)]));
    EXPECT_EQ (dynamic_cast<juce::AudioParameterChoice*> (processor->apvts.getParameter ("oscShape1"))->getIndex (),
               static_cast<int> (juzi::WaveShape::Triangle));

    auto& filter = PluginEditorTestAccess::filterButtons (*editor);
    ASSERT_TRUE (mouse.click (filter[static_cast<size_t> (juzi::FilterType::BandPass)]));
    EXPECT_EQ (dynamic_cast<juce::AudioParameterChoice*> (processor->apvts.getParameter ("filterType"))->getIndex (),
               static_cast<int> (juzi::FilterType::BandPass));
}

TEST_F (EditorTestFixture, ManualMelodyHelperPlaysAndLoopsNotesOnTheKeyboard)
{
    ui::Mouse mouse (*editor);
    auto& helpers = PluginEditorTestAccess::manualTestHelpers (*editor);
    auto& helper = helpers[0];

    EXPECT_EQ (helper.button.getButtonText (), "Manual Tests Helper 1");
    EXPECT_GT (helper.button.getY (), PluginEditorTestAccess::modulationSliders (*editor).back ().back ().getBottom ());
    ASSERT_TRUE (mouse.click (helper.button));
    EXPECT_TRUE (helper.button.getToggleState ());

    PluginEditorTestAccess::updateManualTestHelpers (*editor);
    constexpr std::array<int, 4> melody{60, 62, 64, 67};
    for (size_t i = 0; i < melody.size (); ++i)
    {
        if (i > 0)
        {
            helper.nextStepTimeMs = 0.0;
            PluginEditorTestAccess::updateManualTestHelpers (*editor);
        }

        EXPECT_TRUE (processor->keyboardState.isNoteOn (1, melody[i]));
        if (i > 0)
        {
            EXPECT_FALSE (processor->keyboardState.isNoteOn (1, melody[i - 1]));
        }
    }

    helper.nextStepTimeMs = 0.0;
    PluginEditorTestAccess::updateManualTestHelpers (*editor);
    EXPECT_TRUE (processor->keyboardState.isNoteOn (1, melody[0]));
    EXPECT_FALSE (processor->keyboardState.isNoteOn (1, melody.back ()));

    ASSERT_TRUE (mouse.click (helper.button));
    EXPECT_FALSE (helper.button.getToggleState ());
    EXPECT_FALSE (processor->keyboardState.isNoteOn (1, melody[0]));
}

TEST_F (EditorTestFixture, ManualHarmonyHelperPlaysAndReleasesAChordAndMelody)
{
    ui::Mouse mouse (*editor);
    auto& helper = PluginEditorTestAccess::manualTestHelpers (*editor)[1];

    EXPECT_EQ (helper.button.getButtonText (), "Manual Tests Helper 2");
    ASSERT_TRUE (mouse.click (helper.button));
    EXPECT_TRUE (helper.button.getToggleState ());

    PluginEditorTestAccess::updateManualTestHelpers (*editor);
    constexpr std::array<int, 4> chordAndMelody{48, 52, 55, 72};
    for (const auto note : chordAndMelody)
        EXPECT_TRUE (processor->keyboardState.isNoteOn (1, note));

    ASSERT_TRUE (mouse.click (helper.button));
    EXPECT_FALSE (helper.button.getToggleState ());
    for (const auto note : chordAndMelody)
        EXPECT_FALSE (processor->keyboardState.isNoteOn (1, note));
}

TEST_F (EditorTestFixture, ModulationSliderTextShowsTwoDecimalPlaces)
{
    auto& slider = PluginEditorTestAccess::modulationSliders (*editor)[2][1];
    slider.setValue (0.375, juce::dontSendNotification);
    EXPECT_EQ (slider.getTextFromValue (slider.getValue ()), "0.38");
}
