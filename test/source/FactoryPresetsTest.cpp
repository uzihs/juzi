#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include <PresetData.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

// The presets compiled into the plug-in: well-formed, complete, and sounding clean.

namespace
{
using namespace juzi::test;

// Must list every factory preset; FactoryPresets.EveryEmbeddedPresetDefinesEveryParameterInRange
// fails when a preset is added without updating this list.
const std::vector<juce::String> factoryPresetNames{"Init",  "Dual Lead", "Mod Wheel Lead", "Noise Sweep",
                                                   "Pluck", "Saw Pad",   "Wobble Bass"};

constexpr double sampleRate = 48000.0;

struct EmbeddedPreset
{
    juce::String name;
    std::unique_ptr<juce::XmlElement> xml;
};

std::vector<EmbeddedPreset> getEmbeddedPresets ()
{
    std::vector<EmbeddedPreset> presets;
    const juce::String extension (".juzipreset");

    for (int i = 0; i < PresetData::namedResourceListSize; ++i)
    {
        const juce::String fileName (PresetData::originalFilenames[i]);

        if (!fileName.endsWithIgnoreCase (extension))
            continue;

        int size = 0;
        const auto* data = PresetData::getNamedResource (PresetData::namedResourceList[i], size);
        presets.push_back (
            {fileName.dropLastCharacters (extension.length ()), juce::parseXML (juce::String::fromUTF8 (data, size))});
    }

    return presets;
}

std::map<juce::String, float> getValues (SynthHarness& harness)
{
    std::map<juce::String, float> values;

    for (const auto& id : getAllParameterIds (harness.getProcessor ()))
        values[id] = harness.getParameter (id);

    return values;
}

double getLongestRelease (const SynthHarness& harness)
{
    return std::max (harness.getParameter ("release1"), harness.getParameter ("release2"));
}

class FactoryPresets : public ::testing::TestWithParam<juce::String>
{
protected:
    void SetUp () override { ASSERT_TRUE (harness.loadFactoryPreset (GetParam ())); }

    SynthHarness harness{sampleRate};
};

std::string presetTestName (const ::testing::TestParamInfo<juce::String>& info)
{
    return info.param.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789")
        .toStdString ();
}
} // namespace

TEST (FactoryPresets, EveryEmbeddedPresetDefinesEveryParameterInRange)
{
    SynthHarness harness;
    auto& processor = harness.getProcessor ();
    const auto presets = getEmbeddedPresets ();

    juce::StringArray names;

    for (const auto& preset : presets)
        names.add (preset.name);

    names.sort (true);
    juce::StringArray expectedNames;

    for (const auto& name : factoryPresetNames)
        expectedNames.add (name);

    expectedNames.sort (true);
    EXPECT_EQ (names, expectedNames) << "update factoryPresetNames";

    for (const auto& preset : presets)
    {
        SCOPED_TRACE (preset.name);
        ASSERT_NE (preset.xml, nullptr);
        ASSERT_TRUE (preset.xml->hasTagName ("JuziPreset"));
        const auto* parameters = preset.xml->getChildByName ("Parameters");
        ASSERT_NE (parameters, nullptr);

        std::map<juce::String, int> counts;

        for (const auto* param : parameters->getChildWithTagNameIterator ("PARAM"))
        {
            const auto id = param->getStringAttribute ("id");
            ++counts[id];

            const auto* parameter = juzi::test::findParameter (processor, id);
            EXPECT_NE (parameter, nullptr) << "unknown parameter " << id;

            if (parameter == nullptr)
                continue;

            const auto text = param->getStringAttribute ("value");
            ASSERT_TRUE (text.isNotEmpty () && text.containsOnly ("0123456789.-")) << id << " = \"" << text << "\"";

            const auto value = static_cast<float> (text.getDoubleValue ());
            const auto& range = parameter->getNormalisableRange ();
            EXPECT_GE (value, range.start) << id;
            EXPECT_LE (value, range.end) << id;
            EXPECT_NEAR (range.snapToLegalValue (value), value, 1.0e-4f * std::max (1.0f, value))
                << id << " is between steps";
        }

        for (const auto& id : getAllParameterIds (harness.getProcessor ()))
            EXPECT_EQ (counts[id], 1) << id << " is missing or repeated";
    }
}

TEST_P (FactoryPresets, ASingleHeldNoteIsClean)
{
    constexpr double noteOffTime = 2.0;
    const auto silentFrom = noteOffTime + getLongestRelease (harness) + 0.02;
    const auto output = harness.render (silentFrom + 0.5, {noteOn (0.0, 60, 1.0f), noteOff (noteOffTime, 60)});

    ASSERT_TRUE (allFinite (output));
    EXPECT_FALSE (containsDenormals (output));
    EXPECT_TRUE (channelsAreIdentical (output));
    EXPECT_LE (peak (output), 1.0f) << "clips";

    const auto held = view (output, sampleRate, 0.0, noteOffTime);
    EXPECT_GT (rms (held), 0.01) << "not audible";
    EXPECT_LT (std::abs (mean (held)), 0.01 * rms (held)) << "DC offset";

    EXPECT_EQ (peak (view (output, sampleRate, silentFrom, silentFrom + 0.5)), 0.0f)
        << "still sounding after the release";
}

TEST_P (FactoryPresets, ChordsStayFinite)
{
    // Every voice at full velocity; the level may exceed full scale (a known issue), but the
    // output must stay a usable signal and end after the release.
    std::vector<TimedMidi> events;

    for (const auto note : {36, 48, 55, 60, 64, 67, 72, 79})
    {
        events.push_back (noteOn (0.0, note, 1.0f));
        events.push_back (noteOff (1.5, note));
    }

    const auto silentFrom = 1.5 + getLongestRelease (harness) + 0.02;
    const auto output = harness.render (silentFrom + 0.25, events);

    ASSERT_TRUE (allFinite (output));
    EXPECT_FALSE (containsDenormals (output));
    EXPECT_LT (peak (output), 8.0f);
    EXPECT_GT (rms (view (output, sampleRate, 0.0, 1.5)), 0.01);
    EXPECT_EQ (peak (view (output, sampleRate, silentFrom, silentFrom + 0.25)), 0.0f);
}

TEST_P (FactoryPresets, AStateRoundTripReproducesThePreset)
{
    auto& processor = harness.getProcessor ();
    const auto presetValues = getValues (harness);
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    const auto otherPreset = GetParam () == "Init" ? juce::String ("Saw Pad") : juce::String ("Init");
    ASSERT_TRUE (harness.loadFactoryPreset (otherPreset));
    ASSERT_NE (getValues (harness), presetValues);

    processor.setStateInformation (state.getData (), static_cast<int> (state.getSize ()));

    for (const auto& [id, value] : getValues (harness))
        EXPECT_NEAR (value, presetValues.at (id), 1.0e-5f * std::max (1.0f, std::abs (value))) << id;
}

TEST (FactoryPresets, ModWheelLeadOpensItsFilterWithTheModWheel)
{
    SynthHarness harness (sampleRate);
    ASSERT_TRUE (harness.loadFactoryPreset ("Mod Wheel Lead"));
    const auto output = harness.render (2.0, {noteOn (0.0, 48, 1.0f), controller (1.0, 1, 127)});

    ASSERT_TRUE (allFinite (output));
    EXPECT_LE (peak (output), 1.0f) << "clips with the wheel up";
    const Spectrum wheelDown (view (output, sampleRate, 0.5, 1.0), sampleRate);
    const Spectrum wheelUp (view (output, sampleRate, 1.5, 2.0), sampleRate);
    EXPECT_GT (wheelUp.bandPowerDb (2000.0, 10000.0), wheelDown.bandPowerDb (2000.0, 10000.0) + 20.0);
}

INSTANTIATE_TEST_SUITE_P (Each, FactoryPresets, ::testing::ValuesIn (factoryPresetNames), presetTestName);
