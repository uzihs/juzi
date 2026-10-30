#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/EditorTestFixture.h"

#include <array>

namespace
{
using namespace juzi::test;
using juzi::PluginEditorTestAccess;

juce::String helperName (const char* utf8)
{
    return juce::String (juce::CharPointer_UTF8 (utf8));
}
} // namespace

TEST_F (EditorTestFixture, KnobAndLinearGesturesChangeTheirParameters)
{
    ui::Mouse mouse (*editor);
    auto& cutoff = PluginEditorTestAccess::cutoffSlider (*editor);
    auto* cutoffParameter = juzi::test::findParameter (*processor, "cutoff");
    const auto cutoffTarget = cutoffParameter->getNormalisableRange ().convertFrom0to1 (0.72f);
    ASSERT_TRUE (ui::moveSliderTo (mouse, cutoff, cutoffTarget));
    EXPECT_NEAR (getPlainParameter (*processor, "cutoff"), cutoff.getValue (), 1.0f);

    auto& noise = PluginEditorTestAccess::noiseSlider (*editor);
    auto* noiseParameter = juzi::test::findParameter (*processor, "noiseLevel");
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
    auto* parameter = juzi::test::findParameter (*processor, "cutoff");
    EXPECT_NEAR (cutoff.getValue (), parameter->convertFrom0to1 (parameter->getDefaultValue ()), 1.0f);
}

TEST_F (EditorTestFixture, RadioButtonsSelectOscillatorShapeAndFilterType)
{
    ui::Mouse mouse (*editor);
    auto& osc = PluginEditorTestAccess::oscillators (*editor)[0].shapeButtons;
    ASSERT_TRUE (mouse.click (osc[static_cast<size_t> (juzi::WaveShape::Triangle)]));
    EXPECT_EQ (
        dynamic_cast<juce::AudioParameterChoice*> (juzi::test::findParameter (*processor, "oscShape1"))->getIndex (),
        static_cast<int> (juzi::WaveShape::Triangle));

    auto& filter = PluginEditorTestAccess::filterButtons (*editor);
    ASSERT_TRUE (mouse.click (filter[static_cast<size_t> (juzi::FilterType::BandPass)]));
    EXPECT_EQ (
        dynamic_cast<juce::AudioParameterChoice*> (juzi::test::findParameter (*processor, "filterType"))->getIndex (),
        static_cast<int> (juzi::FilterType::BandPass));
}

TEST_F (EditorTestFixture, ManualMelodyHelperPlaysAndLoopsNotesOnTheKeyboard)
{
    ui::Mouse mouse (*editor);
    auto& helpers = PluginEditorTestAccess::manualTestHelpers (*editor);
    auto& helper = helpers[0];

    EXPECT_NE (dynamic_cast<juce::TextButton*> (&helper.button), nullptr);
    EXPECT_EQ (helper.button.getButtonText (), helperName ("Helper 1 \xc2\xb7 Melody"));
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

    EXPECT_NE (dynamic_cast<juce::TextButton*> (&helper.button), nullptr);
    EXPECT_EQ (helper.button.getButtonText (), helperName ("Helper 2 \xc2\xb7 Chords"));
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

TEST_F (EditorTestFixture, ManualHelperControlsSitRightOfTheKeyboard)
{
    auto& helpers = PluginEditorTestAccess::manualTestHelpers (*editor);
    const auto& keyboard = PluginEditorTestAccess::keyboard (*editor);

    for (auto& helper : helpers)
    {
        EXPECT_EQ (helper.button.getParentComponent (), keyboard.getParentComponent ());
        EXPECT_GT (helper.button.getX (), keyboard.getRight ());
        EXPECT_GE (helper.button.getY (), keyboard.getY ());
        EXPECT_LE (helper.button.getBottom (), keyboard.getBottom ());
        EXPECT_EQ (helper.button.getHeight (), 32);
    }
    EXPECT_EQ (helpers[0].button.getX (), helpers[1].button.getX ());
    EXPECT_EQ (helpers[1].button.getY () - helpers[0].button.getBottom (), 6);

    for (auto* slider : ui::findAll<juce::Slider> (*editor))
        if (slider->getName () == "Helper Rate")
        {
            EXPECT_GT (slider->getX (), helpers[0].button.getRight ());
            EXPECT_LE (slider->getRight (), editor->getWidth ());
        }
}

TEST_F (EditorTestFixture, ManualHelperButtonsShowAnOrangeBackgroundOnlyWhenOn)
{
    ui::Mouse mouse (*editor);
    for (auto& helper : PluginEditorTestAccess::manualTestHelpers (*editor))
    {
        const auto countOrangePixels = [&helper]
        { return ui::countPixelsNear (ui::snapshot (helper.button), juzi::JuziLookAndFeel::accent, 45); };
        EXPECT_LT (countOrangePixels (), 20);
        ASSERT_TRUE (mouse.click (helper.button));
        EXPECT_GT (countOrangePixels (), helper.button.getWidth () * helper.button.getHeight () / 2);
        ASSERT_TRUE (mouse.click (helper.button));
        EXPECT_LT (countOrangePixels (), 20);
    }
}

TEST_F (EditorTestFixture, ManualHelpersSwitchExclusivelyAndAllowBothOff)
{
    ui::Mouse mouse (*editor);
    auto& helpers = PluginEditorTestAccess::manualTestHelpers (*editor);
    EXPECT_FALSE (helpers[0].button.getToggleState ());
    EXPECT_FALSE (helpers[1].button.getToggleState ());

    constexpr std::array<int, 3> selections{0, 1, 0};
    for (const auto selection : selections)
    {
        auto& selected = helpers[static_cast<size_t> (selection)];
        auto& other = helpers[static_cast<size_t> (1 - selection)];
        const auto previousNotes = other.activeNotes;
        const auto previousNoteCount = other.activeNoteCount;

        ASSERT_TRUE (mouse.click (selected.button));
        EXPECT_TRUE (selected.button.getToggleState ());
        EXPECT_FALSE (other.button.getToggleState ());
        EXPECT_EQ (other.activeNoteCount, 0u);
        for (size_t i = 0; i < previousNoteCount; ++i)
            EXPECT_FALSE (processor->keyboardState.isNoteOn (1, previousNotes[i]));

        PluginEditorTestAccess::updateManualTestHelpers (*editor);
        const auto firstNote = selection == 0 ? 60 : 48;
        EXPECT_TRUE (processor->keyboardState.isNoteOn (1, firstNote));
    }

    ASSERT_TRUE (mouse.click (helpers[0].button));
    PluginEditorTestAccess::updateManualTestHelpers (*editor);
    EXPECT_FALSE (helpers[0].button.getToggleState ());
    EXPECT_FALSE (helpers[1].button.getToggleState ());
    EXPECT_FALSE (processor->keyboardState.isNoteOnForChannels (0xffff, 60));
    EXPECT_FALSE (processor->keyboardState.isNoteOnForChannels (0xffff, 48));
}

TEST_F (EditorTestFixture, SharedHelperRateKnobIsReachableBesideTheButtons)
{
    const auto labels = ui::findLabelsWithText (*editor, "Helper Rate");
    ASSERT_EQ (labels.size (), 1u);
    juce::Slider* rate = nullptr;
    for (auto* slider : ui::findAll<juce::Slider> (*editor))
        if (slider->getName () == "Helper Rate")
            rate = slider;
    ASSERT_NE (rate, nullptr);
    EXPECT_TRUE (rate->isRotary ());
    EXPECT_GE (labels[0]->getX (), PluginEditorTestAccess::manualTestHelpers (*editor)[1].button.getRight ());
    EXPECT_LE (labels[0]->getBottom (), rate->getY ());
    EXPECT_EQ (rate->getTextFromValue (2.0), "2.00 steps/s");

    ui::Mouse mouse (*editor);
    ASSERT_TRUE (ui::moveSliderTo (mouse, *rate, 5.0));
    EXPECT_NEAR (rate->getValue (), 5.0, 0.2);
    ASSERT_TRUE (mouse.doubleClick (*rate, ui::getSliderGrabPoint (*rate)));
    EXPECT_DOUBLE_EQ (rate->getValue (), 1000.0 / 350.0);
}

TEST_F (EditorTestFixture, SharedHelperRateControlsBothPhrasesWithoutRestartingThem)
{
    juce::Slider* rate = nullptr;
    for (auto* slider : ui::findAll<juce::Slider> (*editor))
        if (slider->getName () == "Helper Rate")
            rate = slider;
    ASSERT_NE (rate, nullptr);

    for (auto& helper : PluginEditorTestAccess::manualTestHelpers (*editor))
    {
        helper.button.setToggleState (true, juce::dontSendNotification);
        helper.nextStepTimeMs = 0.0;
        helper.step = 0;
        rate->setValue (1000.0 / 350.0, juce::dontSendNotification);
        PluginEditorTestAccess::updateManualTestHelpers (*editor, 10000.0);
        EXPECT_NEAR (helper.nextStepTimeMs, 10350.0, 0.001);
        EXPECT_EQ (helper.step, 1u);

        double nextStep = 10350.0;
        constexpr std::array<std::array<double, 2>, 3> ratesAndIntervals{{{0.5, 2000.0}, {10.0, 100.0}, {2.0, 500.0}}};
        for (const auto& rateAndInterval : ratesAndIntervals)
        {
            rate->setValue (rateAndInterval[0], juce::dontSendNotification);
            const auto previousStep = helper.step;
            PluginEditorTestAccess::updateManualTestHelpers (*editor, nextStep - 1.0);
            EXPECT_EQ (helper.step, previousStep);
            PluginEditorTestAccess::updateManualTestHelpers (*editor, nextStep);
            EXPECT_EQ (helper.step, (previousStep + 1) % 4);
            EXPECT_NEAR (helper.nextStepTimeMs, nextStep + rateAndInterval[1], 0.001);
            nextStep += rateAndInterval[1];
        }
        helper.button.setToggleState (false, juce::dontSendNotification);
        helper.button.onClick ();
    }
}

TEST_F (EditorTestFixture, ModulationSliderTextShowsSignedPercentages)
{
    auto& slider = PluginEditorTestAccess::modulationSliders (*editor)[2][1];
    slider.setValue (0.375, juce::dontSendNotification);
    EXPECT_EQ (slider.getTextFromValue (slider.getValue ()), "+38%");
    EXPECT_NEAR (slider.getValueFromText ("-25%"), -0.25, 1.0e-9);
    EXPECT_NEAR (slider.getValueFromText ("+60"), 0.6, 1.0e-9);
}

TEST_F (EditorTestFixture, ModulationAmountsAreBipolarBarsColouredBySource)
{
    auto& sliders = PluginEditorTestAccess::modulationSliders (*editor);
    for (size_t source = 0; source < sliders.size (); ++source)
        for (auto& slider : sliders[source])
        {
            EXPECT_EQ (slider.getSliderStyle (), juce::Slider::LinearHorizontal);
            EXPECT_TRUE (static_cast<bool> (slider.getProperties ()[juzi::JuziLookAndFeel::bipolarProperty]));
            const auto type = juzi::modSources[source].type;
            EXPECT_EQ (slider.findColour (juce::Slider::trackColourId),
                       type == juzi::ModSourceType::ADSR  ? juzi::JuziLookAndFeel::envColour
                       : type == juzi::ModSourceType::LFO ? juzi::JuziLookAndFeel::lfoColour
                                                          : juzi::JuziLookAndFeel::wheelColour);
        }

    // At zero nothing is filled: no track colour except the centre mark.
    auto& slider = sliders[3][0];
    slider.setValue (0.0, juce::sendNotificationSync);
    const auto bar = slider.getLocalBounds ().withTrimmedRight (52);
    EXPECT_LT (ui::countPixelsNear (ui::snapshot (slider), juzi::JuziLookAndFeel::lfoColour, 10, bar), 5);

    slider.setValue (-1.0, juce::sendNotificationSync);
    const auto image = ui::snapshot (slider);
    const auto leftHalf = bar.withWidth (bar.getWidth () / 2);
    const auto rightHalf = bar.withTrimmedLeft (bar.getWidth () / 2 + 2);
    EXPECT_GT (ui::countPixelsNear (image, juzi::JuziLookAndFeel::lfoColour, 10, leftHalf), 100);
    EXPECT_EQ (ui::countPixelsNear (image, juzi::JuziLookAndFeel::lfoColour, 10, rightHalf), 0);
}

TEST_F (EditorTestFixture, PitchAndModWheelsSitLeftOfTheKeyboard)
{
    auto& pitch = PluginEditorTestAccess::pitchWheel (*editor);
    auto& mod = PluginEditorTestAccess::modWheel (*editor);
    const auto keyboard = PluginEditorTestAccess::keyboard (*editor).getBounds ();

    EXPECT_EQ (pitch.getSliderStyle (), juce::Slider::LinearVertical);
    EXPECT_EQ (mod.getSliderStyle (), juce::Slider::LinearVertical);
    EXPECT_LT (pitch.getRight (), mod.getX ());
    EXPECT_LE (mod.getRight (), keyboard.getX ());
    EXPECT_GE (pitch.getY (), keyboard.getY ());
    EXPECT_LE (pitch.getBottom (), keyboard.getBottom ());

    EXPECT_EQ (pitch.getMaximum (), 16383.0);
    EXPECT_EQ (pitch.getValue (), 8192.0);
    EXPECT_EQ (mod.getMaximum (), 127.0);
    EXPECT_EQ (mod.getValue (), 0.0);
}

TEST_F (EditorTestFixture, PitchWheelBendsWhileMovedAndSpringsBackWhenReleased)
{
    auto& pitch = PluginEditorTestAccess::pitchWheel (*editor);
    pitch.setValue (16383.0, juce::sendNotificationSync);
    EXPECT_EQ (processor->getPitchWheelPosition (), 16383);

    ui::Mouse mouse (*editor);
    const auto centre = pitch.getLocalBounds ().toFloat ().getCentre ();
    ASSERT_TRUE (mouse.drag (pitch, centre, centre.withY (2.0f)));
    EXPECT_EQ (pitch.getValue (), 8192.0);
    EXPECT_EQ (processor->getPitchWheelPosition (), 8192);
}

TEST_F (EditorTestFixture, ModWheelStaysWhereItIsLeft)
{
    auto& mod = PluginEditorTestAccess::modWheel (*editor);
    ui::Mouse mouse (*editor);
    ASSERT_TRUE (ui::moveSliderTo (mouse, mod, 100.0));
    EXPECT_NEAR (mod.getValue (), 100.0, 3.0);
    EXPECT_EQ (processor->getModWheelPosition (), juce::roundToInt (mod.getValue ()));
}

TEST_F (EditorTestFixture, WheelsFollowMidiControllers)
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::pitchWheel (1, 12000), 10);
    midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, 64), 20);
    processor->processBlock (buffer, midi);
    PluginEditorTestAccess::updateVisualisers (*editor);

    EXPECT_EQ (PluginEditorTestAccess::pitchWheel (*editor).getValue (), 12000.0);
    EXPECT_EQ (PluginEditorTestAccess::modWheel (*editor).getValue (), 64.0);
}
