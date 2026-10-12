#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/PluginEditorTestAccess.h"
#include "helpers/SynthHarness.h"
#include "helpers/UiDriver.h"

#include <algorithm>
#include <memory>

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
    EXPECT_EQ (editor->getWidth (), 900);
    EXPECT_EQ (editor->getHeight (), 760);
    EXPECT_EQ (ui::findAll<juce::Slider> (*editor).size (), 25u);
    const auto buttons = ui::findAll<juce::Button> (*editor);
    EXPECT_EQ (buttons.size (), 25u);
    EXPECT_EQ (std::count_if (buttons.begin (), buttons.end (),
                              [this] (const auto* button) { return button->getParentComponent () == editor.get (); }),
               3);
    EXPECT_NE (PluginEditorTestAccess::oscillators (*editor)[0].shapeButtons[0].getParentComponent (), editor.get ());
    EXPECT_NE (PluginEditorTestAccess::filterButtons (*editor)[0].getParentComponent (), editor.get ());
    EXPECT_EQ (ui::findAll<juce::ComboBox> (*editor).size (), 1u);
    EXPECT_EQ (ui::findAll<juce::MidiKeyboardComponent> (*editor).size (), 1u);
    EXPECT_EQ (PluginEditorTestAccess::keyboard (*editor).getRangeStart (), 21);
    EXPECT_EQ (PluginEditorTestAccess::keyboard (*editor).getRangeEnd (), 108);
    EXPECT_NE (dynamic_cast<const juzi::JuziLookAndFeel*> (&editor->getLookAndFeel ()), nullptr);
}

TEST_F (EditorFixture, AdsrControlsAreOwnedByTheirPanel)
{
    const auto& controls = PluginEditorTestAccess::adsrs (*editor)[0];
    EXPECT_NE (controls.attackSlider.getParentComponent (), editor.get ());
    EXPECT_EQ (controls.attackSlider.getParentComponent (), controls.display.getParentComponent ());
}

TEST_F (EditorFixture, LfoControlsAreOwnedByTheirPanel)
{
    const auto& controls = PluginEditorTestAccess::lfos (*editor)[0];
    EXPECT_NE (controls.shapeButtons[0].getParentComponent (), editor.get ());
    EXPECT_EQ (controls.shapeButtons[0].getParentComponent (), controls.visualiser.getParentComponent ());
}

TEST_F (EditorFixture, ModulationControlsAreOwnedByTheirPanel)
{
    const auto& slider = PluginEditorTestAccess::modulationSliders (*editor)[0][0];
    EXPECT_NE (slider.getParentComponent (), editor.get ());
    EXPECT_EQ (slider.getParentComponent (),
               PluginEditorTestAccess::modulationHeaders (*editor)[0].getParentComponent ());
}

TEST_F (EditorFixture, CanOpenAndCloseRepeatedlyAndClearsVisualiserHooks)
{
    for (int i = 0; i < 20; ++i)
    {
        auto instance =
            std::unique_ptr<juzi::PluginEditor> (dynamic_cast<juzi::PluginEditor*> (processor->createEditor ()));
        ASSERT_NE (instance, nullptr);
        EXPECT_EQ (processor->oscVisualiser.load (), &PluginEditorTestAccess::oscilloscope (*instance));
        EXPECT_NE (processor->lfoVisualisers[0].load (), nullptr);
        EXPECT_NE (processor->lfoVisualisers[1].load (), nullptr);
        instance.reset ();
        EXPECT_EQ (processor->oscVisualiser.load (), nullptr);
        EXPECT_EQ (processor->lfoVisualisers[0].load (), nullptr);
        EXPECT_EQ (processor->lfoVisualisers[1].load (), nullptr);
    }
}

TEST_F (EditorFixture, PaintsTheExpectedBackgroundAndSectionLabels)
{
    const auto image = ui::snapshot (*editor);
    EXPECT_GT (ui::countPixelsNear (image, juzi::JuziLookAndFeel::bgDark, 0), 1000);
    EXPECT_TRUE (PluginEditorTestAccess::version (*editor).getText ().startsWith ("juzi "));
    EXPECT_EQ (PluginEditorTestAccess::filterLabel (*editor).getText (), "FILTER");
    EXPECT_EQ (PluginEditorTestAccess::modulationLabel (*editor).getText (), "MOD MATRIX");
    EXPECT_EQ (ui::findLabelsWithText (*editor, "ADSR 1").size (), 1u);
    EXPECT_EQ (ui::findLabelsWithText (*editor, "ADSR 2").size (), 1u);
    EXPECT_EQ (ui::findLabelsWithText (*editor, "LFO 1").size (), 1u);
    EXPECT_EQ (ui::findLabelsWithText (*editor, "LFO 2").size (), 1u);
}

TEST_F (EditorFixture, ControlsAreInsideReachableAndDoNotOverlap)
{
    ui::Mouse mouse (*editor);
    const auto children = editor->getChildren ();

    for (int i = 0; i < children.size (); ++i)
    {
        auto* child = children.getUnchecked (i);
        const auto bounds = child->getBounds ();
        if (!child->isVisible () || bounds.isEmpty ())
            continue;
        EXPECT_TRUE (editor->getLocalBounds ().contains (bounds)) << child->getName ();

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

    for (auto* slider : ui::findAll<juce::Slider> (*editor))
    {
        EXPECT_GE (slider->getWidth (), 24);
        EXPECT_GE (slider->getHeight (), slider->isRotary () ? 24 : 18);
        EXPECT_TRUE (mouse.componentAt (*slider, ui::getSliderGrabPoint (*slider)) != nullptr);
    }

    for (auto* button : ui::findAll<juce::Button> (*editor))
    {
        if (button->getParentComponent () == editor.get ())
        {
            EXPECT_GE (button->getWidth (), 20);
            EXPECT_GE (button->getHeight (), 18);
        }
        EXPECT_TRUE (mouse.componentAt (*button, button->getLocalBounds ().toFloat ().getCentre ()) != nullptr);
    }
}
