#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/PluginEditorTestAccess.h"
#include "helpers/SynthHarness.h"
#include "helpers/UiDriver.h"

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <thread>

namespace
{
using namespace juzi::test;
using juzi::PluginEditorTestAccess;

class EditorFixture : public ::testing::Test
{
protected:
    void SetUp () override
    {
        processor = std::make_unique<juzi::PluginProcessor> ();
        processor->presetManager.setPresetsDirectory (presets.getFile ());
        processor->prepareToPlay (48000.0, 512);
        editor.reset (dynamic_cast<juzi::PluginEditor*> (processor->createEditor ()));
        ASSERT_NE (editor, nullptr);
    }

    void TearDown () override
    {
        editor.reset ();
        ui::pumpMessages ();
    }

    TemporaryDirectory presets;
    std::unique_ptr<juzi::PluginProcessor> processor;
    std::unique_ptr<juzi::PluginEditor> editor;
};
} // namespace

TEST_F (EditorFixture, HasThePlannedSizeAndExpectedControlInventory)
{
    ASSERT_NE (editor, nullptr);
    EXPECT_EQ (editor->getWidth (), 1100);
    EXPECT_EQ (editor->getHeight (), 820);
    // Parameter controls, the manual test helper rate, and the pitch and mod wheels.
    EXPECT_EQ (ui::findAll<juce::Slider> (*editor).size (), 30u);
    // Shape choices for two oscillators and two LFOs, plus the filter type.
    EXPECT_EQ (ui::findAll<juzi::SegmentButton> (*editor).size (), 20u);
    // Preset previous/next/save, octave down/up and the two manual test helpers.
    EXPECT_EQ (ui::findAll<juce::TextButton> (*editor).size (), 7u);
    EXPECT_EQ (PluginEditorTestAccess::noiseSlider (*editor).getParentComponent ()->getName (), "NOISE");
    EXPECT_EQ (PluginEditorTestAccess::modulationSliders (*editor)[0][0].getParentComponent ()->getName (),
               "MODULATION");
    EXPECT_EQ (PluginEditorTestAccess::oscilloscope (*editor).getParentComponent ()->getName (), "SCOPE");
    EXPECT_EQ (ui::findAll<juce::ComboBox> (*editor).size (), 1u);
    EXPECT_EQ (ui::findAll<juce::MidiKeyboardComponent> (*editor).size (), 1u);
    EXPECT_EQ (PluginEditorTestAccess::keyboard (*editor).getRangeStart (), 36);
    EXPECT_EQ (PluginEditorTestAccess::keyboard (*editor).getRangeEnd (), 84);
    EXPECT_NE (dynamic_cast<const juzi::JuziLookAndFeel*> (&editor->getLookAndFeel ()), nullptr);
}

TEST_F (EditorFixture, CanOpenAndCloseRepeatedlyDuringAudioProcessing)
{
    editor.reset ();
    std::atomic<int> processedBlocks{0};
    std::jthread audioThread (
        [this, &processedBlocks] (std::stop_token stop)
        {
            juce::AudioBuffer<float> audio (2, 512);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 69, 1.0f), 0);
            while (!stop.stop_requested ())
            {
                processor->processBlock (audio, midi);
                midi.clear ();
                ++processedBlocks;
                processedBlocks.notify_one ();
            }
        });

    auto waitForAudioBlock = [&processedBlocks]
    {
        const auto previous = processedBlocks.load ();
        processedBlocks.wait (previous);
    };
    waitForAudioBlock ();
    for (int i = 0; i < 20; ++i)
    {
        auto instance =
            std::unique_ptr<juzi::PluginEditor> (dynamic_cast<juzi::PluginEditor*> (processor->createEditor ()));
        EXPECT_NE (instance, nullptr);
        if (instance != nullptr)
            PluginEditorTestAccess::updateVisualisers (*instance);
        waitForAudioBlock ();
        instance.reset ();
        waitForAudioBlock ();
    }
    audioThread.request_stop ();
    audioThread.join ();
    EXPECT_GT (processedBlocks.load (), 40);

    std::array<float, 512> samples{};
    EXPECT_GT (processor->oscDisplaySamples.popSamples (samples.data (), 512), 0);
    for (auto& lfo : processor->lfoDisplaySamples)
        EXPECT_GT (lfo.popSamples (samples.data (), 512), 0);
}

TEST_F (EditorFixture, PaintsTheExpectedBackgroundAndSectionLabels)
{
    const auto image = ui::snapshot (*editor);
    EXPECT_GT (ui::countPixelsNear (image, juzi::JuziLookAndFeel::bgDark, 0), 1000);
    EXPECT_EQ (PluginEditorTestAccess::logo (*editor).getText (), "juzi");
    EXPECT_TRUE (PluginEditorTestAccess::version (*editor).getText ().containsChar ('.'));
    EXPECT_EQ (PluginEditorTestAccess::filterLabel (*editor).getText (), "FILTER");
    EXPECT_EQ (PluginEditorTestAccess::modulationLabel (*editor).getText (), "MODULATION");
    EXPECT_EQ (PluginEditorTestAccess::oscillators (*editor)[1].section.getTitleLabel ().getText (), "OSC 2");
    EXPECT_EQ (PluginEditorTestAccess::adsrs (*editor)[0].section.getTitleLabel ().getText (), "ENV 1");
    EXPECT_EQ (PluginEditorTestAccess::adsrs (*editor)[1].section.getTitleLabel ().getText (), "ENV 2");
    EXPECT_EQ (PluginEditorTestAccess::lfos (*editor)[0].section.getTitleLabel ().getText (), "LFO 1");
    EXPECT_EQ (PluginEditorTestAccess::lfos (*editor)[1].section.getTitleLabel ().getText (), "LFO 2");

    const juce::StringArray rows{"ENV 1", "ENV 2", "LFO 1", "LFO 2", "MOD WHEEL"};
    for (size_t i = 0; i < PluginEditorTestAccess::modulationRows (*editor).size (); ++i)
        EXPECT_EQ (PluginEditorTestAccess::modulationRows (*editor)[i].getText (), rows[static_cast<int> (i)]);
}

TEST_F (EditorFixture, ControlsAreInsideReachableAndDoNotOverlap)
{
    ui::Mouse mouse (*editor);
    const auto checkChildren = [&] (const auto& self, juce::Component& parent) -> void
    {
        const auto children = parent.getChildren ();
        for (int i = 0; i < children.size (); ++i)
        {
            auto* child = children.getUnchecked (i);
            const auto bounds = child->getBounds ();
            if (child->isVisible () && !bounds.isEmpty ())
            {
                EXPECT_TRUE (parent.getLocalBounds ().contains (bounds)) << child->getName ();

                for (int j = i + 1; j < children.size (); ++j)
                {
                    auto* other = children.getUnchecked (j);
                    if (other->isVisible () && !other->getBounds ().isEmpty ())
                    {
                        EXPECT_FALSE (bounds.intersects (other->getBounds ()))
                            << "child " << i << " " << bounds.toString () << " overlaps child " << j << " "
                            << other->getBounds ().toString ();
                    }
                }
            }

            self (self, *child);
        }
    };
    checkChildren (checkChildren, *editor);

    for (auto* slider : ui::findAll<juce::Slider> (*editor))
    {
        EXPECT_GE (slider->getWidth (), 24);
        EXPECT_GE (slider->getHeight (), slider->isRotary () ? 24 : 18);
        EXPECT_TRUE (mouse.componentAt (*slider, ui::getSliderGrabPoint (*slider)) != nullptr);
    }

    for (auto* button : ui::findAll<juce::Button> (*editor))
    {
        // The keyboard's own scroll buttons are hidden; the octave buttons replace them.
        if (!button->isShowing ())
            continue;

        EXPECT_GE (button->getWidth (), 20);
        EXPECT_GE (button->getHeight (), 18);
        EXPECT_TRUE (mouse.componentAt (*button, button->getLocalBounds ().toFloat ().getCentre ()) != nullptr);
    }
}

TEST_F (EditorFixture, OctaveButtonsMoveTheFourOctaveKeyboardWindow)
{
    ui::Mouse mouse (*editor);
    auto& keyboard = PluginEditorTestAccess::keyboard (*editor);
    auto& down = PluginEditorTestAccess::octaveDownButton (*editor);
    auto& up = PluginEditorTestAccess::octaveUpButton (*editor);
    auto& range = PluginEditorTestAccess::octaveRangeLabel (*editor);
    const auto dash = juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x93 "));
    EXPECT_EQ (range.getText (), "C2" + dash + "C6");

    ASSERT_TRUE (mouse.click (up));
    EXPECT_EQ (keyboard.getRangeStart (), 48);
    EXPECT_EQ (keyboard.getRangeEnd (), 96);
    EXPECT_EQ (range.getText (), "C3" + dash + "C7");

    ASSERT_TRUE (mouse.click (up));
    EXPECT_EQ (keyboard.getRangeEnd (), 108);
    EXPECT_FALSE (up.isEnabled ());

    for (int i = 0; i < 3; ++i)
        ASSERT_TRUE (mouse.click (down));
    EXPECT_EQ (keyboard.getRangeStart (), 24);
    EXPECT_FALSE (down.isEnabled ());
    EXPECT_TRUE (up.isEnabled ());

    // The visible white keys fill the keyboard's width.
    EXPECT_NEAR (keyboard.getKeyWidth () * 29.0f, static_cast<float> (keyboard.getWidth ()), 1.0f);
}
