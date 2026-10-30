#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/SynthHarness.h"
#include "helpers/UiDriver.h"

namespace
{
const juce::StringArray factoryPresetNames{"Init",  "Dual Lead", "Mod Wheel Lead", "Noise Sweep",
                                           "Pluck", "Saw Pad",   "Wobble Bass"};

class ChangeCounter final : public juce::ChangeListener
{
public:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { ++count; }
    int count = 0;
};

juce::String join (const juce::StringArray& names)
{
    return names.joinIntoString (" | ");
}

class PresetManager : public ::testing::Test
{
protected:
    // A nested folder, so a preset escaping into the parent folder can be detected.
    PresetManager () { presets ().setPresetsDirectory (harness.getPresetsDirectory ().getChildFile ("Presets")); }

    juzi::PresetManager& presets () { return harness.getProcessor ().presetManager; }
    juce::File directory () { return presets ().getPresetsDirectory (); }
    juce::File presetFile (const juce::String& name)
    {
        return directory ().getChildFile (name + juzi::PresetManager::fileExtension);
    }

    int indexOf (const juce::String& name, bool userPreset)
    {
        const auto names = presets ().getPresetNames ();
        const auto first = userPreset ? presets ().getNumInternalPresets () : 0;
        const auto last = userPreset ? names.size () : presets ().getNumInternalPresets ();

        for (int i = first; i < last; ++i)
            if (names[i] == name)
                return i;

        return -1;
    }

    juce::StringArray userPresetNames ()
    {
        auto names = presets ().getPresetNames ();
        names.removeRange (0, presets ().getNumInternalPresets ());
        return names;
    }

    // Rescans the presets folder, as happens when the plug-in is reopened.
    void rescan () { presets ().setPresetsDirectory (directory ()); }

    juzi::test::SynthHarness harness;
};
} // namespace

TEST_F (PresetManager, StartsWithTheInitPresetLoaded)
{
    EXPECT_EQ (presets ().getCurrentIndex (), 0);
    EXPECT_EQ (presets ().getPresetNames ()[0], "Init");
    EXPECT_FLOAT_EQ (harness.getParameter ("modADSR1ToVCA"), 1.0f);
    EXPECT_FLOAT_EQ (harness.getParameter ("oscLevel1"), 1.0f);
}

TEST_F (PresetManager, ListsFactoryPresetsFirstWithInitOnTop)
{
    EXPECT_EQ (presets ().getNumInternalPresets (), factoryPresetNames.size ());
    EXPECT_EQ (join (presets ().getPresetNames ()), join (factoryPresetNames));
}

TEST_F (PresetManager, SavingCreatesAFileAndSelectsTheNewPreset)
{
    ASSERT_TRUE (presets ().savePreset ("My Patch"));

    EXPECT_TRUE (presetFile ("My Patch").existsAsFile ());
    EXPECT_EQ (join (userPresetNames ()), "My Patch");
    EXPECT_EQ (presets ().getCurrentIndex (), indexOf ("My Patch", true));
}

TEST_F (PresetManager, SavedPresetRestoresEveryParameter)
{
    auto& processor = harness.getProcessor ();
    juce::Random random (1234);

    for (auto* parameter : processor.getParameters ())
        parameter->setValueNotifyingHost (random.nextFloat ());

    std::vector<float> saved;
    for (auto* parameter : processor.getParameters ())
        saved.push_back (parameter->getValue ());

    ASSERT_TRUE (presets ().savePreset ("Everything"));
    ASSERT_TRUE (presets ().loadPreset (0));

    ASSERT_TRUE (presets ().loadPreset (indexOf ("Everything", true)));

    for (size_t i = 0; i < saved.size (); ++i)
    {
        auto* parameter = processor.getParameters ()[static_cast<int> (i)];
        EXPECT_NEAR (parameter->getValue (), saved[i], 1.0e-6f) << parameter->getName (100);
    }
}

TEST_F (PresetManager, SaveTrimsWhitespaceAndRejectsEmptyNames)
{
    EXPECT_FALSE (presets ().savePreset (""));
    EXPECT_FALSE (presets ().savePreset ("   \t "));
    EXPECT_EQ (userPresetNames ().size (), 0);

    ASSERT_TRUE (presets ().savePreset ("  Lead  "));
    EXPECT_TRUE (presetFile ("Lead").existsAsFile ());
    EXPECT_EQ (join (userPresetNames ()), "Lead");
}

TEST_F (PresetManager, SaveKeepsFilesInsideThePresetsFolder)
{
    ASSERT_TRUE (presets ().savePreset ("../a/b:c*?\"<>|"));

    juce::Array<juce::File> everything;
    directory ().getParentDirectory ().findChildFiles (everything, juce::File::findFiles, false, "*.juzipreset");
    EXPECT_TRUE (everything.isEmpty ()) << "a preset escaped into "
                                        << directory ().getParentDirectory ().getFullPathName ();

    const auto files = directory ().findChildFiles (juce::File::findFiles, true, "*.juzipreset");
    ASSERT_EQ (files.size (), 1);
    EXPECT_EQ (files[0].getParentDirectory (), directory ());
    EXPECT_EQ (userPresetNames ().size (), 1);
}

TEST_F (PresetManager, SavingUnderAnExistingNameOverwritesThatPreset)
{
    harness.setParameter ("cutoff", 500.0f);
    ASSERT_TRUE (presets ().savePreset ("Bass"));
    harness.setParameter ("cutoff", 900.0f);
    ASSERT_TRUE (presets ().savePreset ("Bass"));

    EXPECT_EQ (join (userPresetNames ()), "Bass");

    harness.setParameter ("cutoff", 5000.0f);
    ASSERT_TRUE (presets ().loadPreset (indexOf ("Bass", true)));
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 900.0f);
}

TEST_F (PresetManager, UserPresetWithAFactoryNameIsKeptSeparate)
{
    harness.setParameter ("cutoff", 777.0f);
    ASSERT_TRUE (presets ().savePreset ("Init"));

    const auto userIndex = indexOf ("Init", true);
    ASSERT_GE (userIndex, presets ().getNumInternalPresets ());
    EXPECT_EQ (presets ().getCurrentIndex (), userIndex);

    ASSERT_TRUE (presets ().loadPreset (0));
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 2000.0f);

    ASSERT_TRUE (presets ().loadPreset (userIndex));
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 777.0f);
}

TEST_F (PresetManager, UserPresetsAreSortedCaseInsensitively)
{
    for (auto name : {"gamma", "Alpha", "beta"})
        ASSERT_TRUE (presets ().savePreset (name));

    EXPECT_EQ (join (userPresetNames ()), "Alpha | beta | gamma");
}

TEST_F (PresetManager, IgnoresFilesWithOtherExtensions)
{
    ASSERT_TRUE (directory ().getChildFile ("notes.txt").replaceWithText ("hello"));
    ASSERT_TRUE (directory ().getChildFile ("patch.xml").replaceWithText ("<JuziPreset/>"));
    ASSERT_TRUE (directory ().getChildFile ("sub").getChildFile ("Nested.juzipreset").create ());
    rescan ();

    EXPECT_EQ (userPresetNames ().size (), 0);
}

TEST_F (PresetManager, CorruptPresetIsListedButLoadingItChangesNothing)
{
    ASSERT_TRUE (presetFile ("Broken").replaceWithText ("this is not xml <<<"));
    ASSERT_TRUE (presetFile ("Wrong Root").replaceWithText ("<Something><Parameters/></Something>"));
    ASSERT_TRUE (presetFile ("No State").replaceWithText ("<JuziPreset><Other/></JuziPreset>"));
    ASSERT_TRUE (presetFile ("Empty").replaceWithText (""));
    rescan ();
    ASSERT_EQ (userPresetNames ().size (), 4);

    ASSERT_TRUE (presets ().loadPreset (0));
    harness.setParameter ("cutoff", 321.0f);

    for (auto name : {"Broken", "Wrong Root", "No State", "Empty"})
    {
        EXPECT_FALSE (presets ().loadPreset (indexOf (name, true))) << name;
        EXPECT_EQ (presets ().getCurrentIndex (), 0) << name;
        EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 321.0f) << name;
    }
}

TEST_F (PresetManager, PresetFileDeletedAfterScanningFailsToLoad)
{
    ASSERT_TRUE (presets ().savePreset ("Gone"));
    ASSERT_TRUE (presets ().loadPreset (0));
    ASSERT_TRUE (presetFile ("Gone").deleteFile ());

    EXPECT_FALSE (presets ().loadPreset (indexOf ("Gone", true)));
    EXPECT_EQ (presets ().getCurrentIndex (), 0);
}

TEST_F (PresetManager, RejectsOutOfRangeIndices)
{
    EXPECT_FALSE (presets ().loadPreset (-1));
    EXPECT_FALSE (presets ().loadPreset (presets ().getPresetNames ().size ()));
    EXPECT_FALSE (presets ().loadPreset (1000));
    EXPECT_EQ (presets ().getCurrentIndex (), 0);
}

TEST_F (PresetManager, NextAndPreviousStepThroughTheListAndStopAtTheEnds)
{
    ASSERT_TRUE (presets ().savePreset ("User"));
    ASSERT_TRUE (presets ().loadPreset (0));
    const auto count = presets ().getPresetNames ().size ();

    presets ().loadPrevious ();
    EXPECT_EQ (presets ().getCurrentIndex (), 0);

    for (int expected = 1; expected < count; ++expected)
    {
        presets ().loadNext ();
        EXPECT_EQ (presets ().getCurrentIndex (), expected);
    }

    presets ().loadNext ();
    EXPECT_EQ (presets ().getCurrentIndex (), count - 1);

    presets ().loadPrevious ();
    EXPECT_EQ (presets ().getCurrentIndex (), count - 2);
}

TEST_F (PresetManager, StepsLoadTheParametersOfEachPreset)
{
    // Wobble Bass is the last factory preset and uses a 350 Hz low pass.
    for (int i = 1; i < presets ().getNumInternalPresets (); ++i)
        presets ().loadNext ();

    EXPECT_EQ (presets ().getPresetNames ()[presets ().getCurrentIndex ()], "Wobble Bass");
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 350.0f);
    EXPECT_FLOAT_EQ (harness.getParameter ("filterType"), 1.0f);
}

TEST_F (PresetManager, NextWithoutSelectionLoadsTheFirstPresetAndPreviousDoesNothing)
{
    presets ().clearCurrentSelection ();
    harness.setParameter ("cutoff", 123.0f);

    presets ().loadPrevious ();
    EXPECT_EQ (presets ().getCurrentIndex (), -1);
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 123.0f);

    presets ().loadNext ();
    EXPECT_EQ (presets ().getCurrentIndex (), 0);
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 2000.0f);
}

TEST_F (PresetManager, ClearingTheSelectionKeepsParameterValues)
{
    harness.setParameter ("cutoff", 4321.0f);
    presets ().clearCurrentSelection ();

    EXPECT_EQ (presets ().getCurrentIndex (), -1);
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 4321.0f);
}

TEST_F (PresetManager, SelectionFollowsThePresetWhenTheListChanges)
{
    ASSERT_TRUE (presets ().savePreset ("Middle"));
    ASSERT_TRUE (presets ().savePreset ("Zebra"));
    ASSERT_TRUE (presets ().loadPreset (indexOf ("Zebra", true)));

    // A preset added from outside (e.g. copied in by the user) sorts before the selection.
    ASSERT_TRUE (presetFile ("Middle").copyFileTo (presetFile ("Aardvark")));
    rescan ();

    EXPECT_EQ (presets ().getPresetNames ()[presets ().getCurrentIndex ()], "Zebra");
}

TEST_F (PresetManager, FactorySelectionSurvivesARescan)
{
    ASSERT_TRUE (presets ().loadPreset (3));
    ASSERT_TRUE (presets ().savePreset ("Extra"));
    ASSERT_TRUE (presets ().loadPreset (3));
    rescan ();

    EXPECT_EQ (presets ().getCurrentIndex (), 3);
}

TEST_F (PresetManager, SelectionIsClearedWhenTheSelectedPresetDisappears)
{
    ASSERT_TRUE (presets ().savePreset ("Temporary"));
    ASSERT_TRUE (presetFile ("Temporary").deleteFile ());
    rescan ();

    EXPECT_EQ (presets ().getCurrentIndex (), -1);
    EXPECT_EQ (userPresetNames ().size (), 0);
}

TEST_F (PresetManager, BroadcastsChangesForLoadSaveAndClear)
{
    ChangeCounter counter;
    presets ().addChangeListener (&counter);

    auto changesAfter = [&] (auto&& action)
    {
        juzi::test::ui::pumpMessages ();
        counter.count = 0;
        action ();
        juzi::test::ui::pumpMessages ();
        return counter.count;
    };

    EXPECT_GE (changesAfter ([&] { presets ().loadPreset (2); }), 1);
    EXPECT_GE (changesAfter ([&] { presets ().savePreset ("Saved"); }), 1);
    EXPECT_GE (changesAfter ([&] { presets ().clearCurrentSelection (); }), 1);
    EXPECT_EQ (changesAfter ([&] { presets ().loadPreset (99); }), 0);

    presets ().removeChangeListener (&counter);
}

TEST_F (PresetManager, SavedFileFormatIsStable)
{
    // User presets must stay loadable by future versions: keep this format backwards compatible.
    ASSERT_TRUE (presets ().savePreset ("Format"));

    const auto xml = juce::XmlDocument::parse (presetFile ("Format"));
    ASSERT_NE (xml, nullptr);
    EXPECT_TRUE (xml->hasTagName ("JuziPreset"));

    const auto* state = xml->getFirstChildElement ();
    ASSERT_NE (state, nullptr);
    EXPECT_TRUE (state->hasTagName ("Parameters"));
    EXPECT_EQ (state->getIntAttribute (juzi::Parameters::outputVolumeStateVersionProperty),
               juzi::Parameters::outputVolumeStateVersion);

    juce::StringArray ids;
    for (const auto* param : state->getChildWithTagNameIterator ("PARAM"))
    {
        ids.add (param->getStringAttribute ("id"));
        EXPECT_TRUE (param->hasAttribute ("value"));
    }

    ids.sort (false);
    auto expected = juzi::test::getAllParameterIds (harness.getProcessor ());
    expected.sort (false);
    EXPECT_EQ (join (ids), join (expected));
}

TEST_F (PresetManager, LoadsHandWrittenPresetFiles)
{
    // The minimal format a user (or an older version) might produce.
    ASSERT_TRUE (presetFile ("Handmade")
                     .replaceWithText (
                         R"(<?xml version="1.0" encoding="UTF-8"?>
<JuziPreset>
  <Parameters>
    <PARAM id="cutoff" value="1500.0"/>
    <PARAM id="filterType" value="2"/>
    <PARAM id="oscShape1" value="3"/>
    <PARAM id="outputVolume" value="0.0"/>
  </Parameters>
</JuziPreset>)"));
    rescan ();

    ASSERT_TRUE (presets ().loadPreset (indexOf ("Handmade", true)));
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 1500.0f);
    EXPECT_FLOAT_EQ (harness.getParameter ("filterType"), 2.0f);
    EXPECT_FLOAT_EQ (harness.getParameter ("oscShape1"), 3.0f);
    EXPECT_FLOAT_EQ (harness.getParameter ("outputVolume"), juzi::Parameters::outputVolumeMinimumDb);
}

TEST_F (PresetManager, DefaultFolderIsInTheUserApplicationDataDirectory)
{
    juzi::PluginProcessor fresh;
    const auto expected = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("Juzi")
                              .getChildFile ("Presets");
    EXPECT_EQ (fresh.presetManager.getPresetsDirectory (), expected);
}
