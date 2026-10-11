#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/EditorTestFixture.h"

namespace
{
using namespace juzi::test;
using juzi::PluginEditorTestAccess;
}

TEST_F (EditorTestFixture, ComboContainsFactoryAndUserPresetsWithIndexBasedIds)
{
    auto& combo = PluginEditorTestAccess::presetCombo (*editor);
    const auto names = processor->presetManager.getPresetNames();
    ASSERT_EQ (names.size(), processor->presetManager.getNumInternalPresets());
    ASSERT_EQ (combo.getNumItems(), names.size());

    for (int i = 0; i < names.size(); ++i)
    {
        EXPECT_EQ (combo.getItemText (i), names[i]);
        EXPECT_EQ (combo.getItemId (i), i + 1);
    }

    ASSERT_TRUE (processor->presetManager.savePreset ("UI User Preset"));
    ui::pumpMessages();
    EXPECT_EQ (combo.getNumItems(), names.size() + 1);
    EXPECT_EQ (combo.getItemText (combo.getNumItems() - 1), "UI User Preset");
    EXPECT_EQ (combo.getItemId (combo.getNumItems() - 1), names.size() + 1);
}

TEST_F (EditorTestFixture, SelectingItemsAndNavigationLoadPresetsAndUpdateEnableStates)
{
    auto& combo = PluginEditorTestAccess::presetCombo (*editor);
    auto& previous = PluginEditorTestAccess::previousButton (*editor);
    auto& next = PluginEditorTestAccess::nextButton (*editor);
    const auto names = processor->presetManager.getPresetNames();
    ASSERT_GT (names.size(), 1);

    EXPECT_FALSE (previous.isEnabled());
    EXPECT_TRUE (next.isEnabled());
    ui::Mouse mouse (*editor);
    ASSERT_TRUE (mouse.click (next));
    ui::pumpMessages();
    EXPECT_EQ (processor->presetManager.getCurrentIndex(), 1);
    EXPECT_EQ (combo.getSelectedId(), 2);
    EXPECT_TRUE (previous.isEnabled());

    combo.setSelectedId (1, juce::sendNotificationSync);
    EXPECT_EQ (processor->presetManager.getCurrentIndex(), 0);
    EXPECT_EQ (combo.getSelectedId(), 1);

    processor->presetManager.loadPreset (names.size() - 1);
    ui::pumpMessages();
    EXPECT_FALSE (next.isEnabled());
    EXPECT_TRUE (previous.isEnabled());
    ASSERT_TRUE (mouse.click (previous));
    ui::pumpMessages();
    EXPECT_EQ (processor->presetManager.getCurrentIndex(), names.size() - 2);
}

TEST_F (EditorTestFixture, PresetBarRefreshesAfterSaveAndStateRecall)
{
    auto& combo = PluginEditorTestAccess::presetCombo (*editor);
    const auto originalCount = combo.getNumItems();
    ASSERT_TRUE (processor->presetManager.savePreset ("Saved From Test"));
    ui::pumpMessages();
    EXPECT_EQ (combo.getNumItems(), originalCount + 1);
    EXPECT_EQ (combo.getSelectedId(), originalCount + 1);

    juce::MemoryBlock state;
    processor->getStateInformation (state);
    processor->presetManager.clearCurrentSelection();
    processor->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    ui::pumpMessages();
    EXPECT_EQ (processor->presetManager.getCurrentIndex(), -1);
    EXPECT_EQ (combo.getSelectedId(), 0);
}

TEST_F (EditorTestFixture, SaveDialogIsAvailableWhenARealDisplayExists)
{
    if (! ui::canCreateDesktopWindows())
    {
        if (ui::isDisplayRequired())
            FAIL() << "JUZI_TEST_REQUIRE_DISPLAY=1 but no display is available";
        GTEST_SKIP() << "save dialog needs a desktop display";
    }

    PluginEditorTestAccess::saveButton (*editor).triggerClick();
    ui::pumpMessages (50);
    auto* dialog = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
    ASSERT_NE (dialog, nullptr);
    dialog->exitModalState (0);
    ui::pumpMessages();
}

TEST_F (EditorTestFixture, SaveDialogCanBeDismissedAfterEditorIsDestroyed)
{
    if (! ui::canCreateDesktopWindows())
    {
        if (ui::isDisplayRequired())
            FAIL() << "JUZI_TEST_REQUIRE_DISPLAY=1 but no display is available";
        GTEST_SKIP() << "save dialog needs a desktop display";
    }

    PluginEditorTestAccess::saveButton (*editor).triggerClick();
    ui::pumpMessages (50);
    auto* dialog = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
    ASSERT_NE (dialog, nullptr);

    editor.reset();
    dialog->exitModalState (1);
    ui::pumpMessages();

    EXPECT_EQ (juce::Component::getCurrentlyModalComponent(), nullptr);
}
