#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/EditorTestFixture.h"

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
    const auto cutoffTarget = cutoffParameter->getNormalisableRange().convertFrom0to1 (0.72f);
    ASSERT_TRUE (ui::moveSliderTo (mouse, cutoff, cutoffTarget));
    EXPECT_NEAR (getPlainParameter (*processor, "cutoff"), cutoff.getValue(), 1.0f);

    auto& noise = PluginEditorTestAccess::noiseSlider (*editor);
    auto* noiseParameter = processor->apvts.getParameter ("noiseLevel");
    const auto noiseTarget = noiseParameter->getNormalisableRange().convertFrom0to1 (0.6f);
    ASSERT_TRUE (ui::moveSliderTo (mouse, noise, noiseTarget));
    EXPECT_NEAR (getPlainParameter (*processor, "noiseLevel"), noise.getValue(), 0.01f);
}

TEST_F (EditorTestFixture, DoubleClickRestoresTheParameterDefault)
{
    auto& cutoff = PluginEditorTestAccess::cutoffSlider (*editor);
    ui::Mouse mouse (*editor);
    ASSERT_TRUE (ui::moveSliderTo (mouse, cutoff, 15000.0));
    ASSERT_NE (cutoff.getValue(), cutoff.getMinimum());

    ASSERT_TRUE (mouse.doubleClick (cutoff, ui::getSliderGrabPoint (cutoff)));
    auto* parameter = processor->apvts.getParameter ("cutoff");
    EXPECT_NEAR (cutoff.getValue(), parameter->convertFrom0to1 (parameter->getDefaultValue()), 1.0f);
}

TEST_F (EditorTestFixture, RadioButtonsSelectOscillatorShapeAndFilterType)
{
    ui::Mouse mouse (*editor);
    auto& osc = PluginEditorTestAccess::oscillators (*editor)[0].shapeButtons;
    ASSERT_TRUE (mouse.click (osc[static_cast<size_t> (juzi::WaveShape::Triangle)]));
    EXPECT_EQ (dynamic_cast<juce::AudioParameterChoice*> (processor->apvts.getParameter ("oscShape1"))->getIndex(),
               static_cast<int> (juzi::WaveShape::Triangle));

    auto& filter = PluginEditorTestAccess::filterButtons (*editor);
    ASSERT_TRUE (mouse.click (filter[static_cast<size_t> (juzi::FilterType::BandPass)]));
    EXPECT_EQ (dynamic_cast<juce::AudioParameterChoice*> (processor->apvts.getParameter ("filterType"))->getIndex(),
               static_cast<int> (juzi::FilterType::BandPass));
}

TEST_F (EditorTestFixture, OnScreenKeyboardProducesTheSelectedPitchEndToEnd)
{
    auto& keyboard = PluginEditorTestAccess::keyboard (*editor);
    keyboard.setScrollButtonsVisible (false);
    const auto key = keyboard.getRectangleForKey (69);
    ASSERT_FALSE (key.isEmpty());
    const auto position = key.getCentre();
    ASSERT_EQ (keyboard.getNoteAndVelocityAtPosition (position).note, 69);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent press (juce::Desktop::getInstance().getMainMouseSource(),
                                  position,
                                  juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                  juce::MouseInputSource::defaultPressure,
                                  juce::MouseInputSource::defaultOrientation,
                                  juce::MouseInputSource::defaultRotation,
                                  juce::MouseInputSource::defaultTiltX,
                                  juce::MouseInputSource::defaultTiltY,
                                  &keyboard,
                                  &keyboard,
                                  now,
                                  position,
                                  now,
                                  1,
                                  false);
    keyboard.mouseDown (press);
    ASSERT_TRUE (processor->keyboardState.isNoteOn (1, 69));

    juce::AudioBuffer<float> output (2, 24000);
    juce::MidiBuffer midi;
    processor->processBlock (output, midi);
    const auto measured = zeroCrossingFrequency (view (output, 48000.0, 0.1, 0.4), 48000.0);
    EXPECT_NEAR (measured, 440.0, 0.5);

    keyboard.mouseUp (press);
    EXPECT_FALSE (processor->keyboardState.isNoteOn (1, 69));
}

TEST_F (EditorTestFixture, ModulationSliderTextShowsTwoDecimalPlaces)
{
    auto& slider = PluginEditorTestAccess::modulationSliders (*editor)[2][1];
    slider.setValue (0.375, juce::dontSendNotification);
    EXPECT_EQ (slider.getTextFromValue (slider.getValue()), "0.38");
}
