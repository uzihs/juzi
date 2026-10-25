#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/SynthHarness.h"

#include <cmath>
#include <map>
#include <memory>
#include <thread>
#include <utility>

// Session recall through getStateInformation/setStateInformation: what a host stores in a project
// and hands back when the project is reopened.

namespace
{
using juzi::test::SynthHarness;

using ParameterValues = std::map<juce::String, float>; // plain values by parameter ID

ParameterValues getValues (juce::AudioProcessor& processor)
{
    ParameterValues values;

    for (auto* parameter : processor.getParameters ())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            values[ranged->paramID] = ranged->convertFrom0to1 (ranged->getValue ());

    return values;
}

// Moves every parameter away from its default, each to a different relative position, so a
// round trip that drops or mixes up any parameter is caught.
void setDistinctiveValues (juce::AudioProcessor& processor)
{
    const auto& parameters = processor.getParameters ();

    for (int i = 0; i < parameters.size (); ++i)
    {
        auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (parameters[i]);
        ASSERT_NE (parameter, nullptr);

        const auto defaultValue = parameter->convertFrom0to1 (parameter->getDefaultValue ());

        for (const auto offset : {0.37f, 0.5f, 0.71f})
        {
            parameter->setValueNotifyingHost (
                std::fmod (parameter->getDefaultValue () + offset + 0.031f * static_cast<float> (i), 1.0f));

            if (std::abs (parameter->convertFrom0to1 (parameter->getValue ()) - defaultValue) > 1.0e-3f)
                break;
        }
    }
}

juce::MemoryBlock getState (juce::AudioProcessor& processor)
{
    juce::MemoryBlock state;
    processor.getStateInformation (state);
    return state;
}

void setState (juce::AudioProcessor& processor, const juce::MemoryBlock& state)
{
    processor.setStateInformation (state.getData (), static_cast<int> (state.getSize ()));
}

void expectValuesEqual (const ParameterValues& actual, const ParameterValues& expected)
{
    ASSERT_EQ (actual.size (), expected.size ());

    for (const auto& [id, value] : expected)
    {
        const auto found = actual.find (id);
        ASSERT_NE (found, actual.end ()) << id;
        EXPECT_NEAR (found->second, value, 1.0e-5f * std::max (1.0f, std::abs (value))) << id;
    }
}

class ScopedWrapperType
{
public:
    explicit ScopedWrapperType (juce::AudioProcessor::WrapperType type)
    {
        juce::AudioProcessor::setTypeOfNextNewPlugin (type);
    }

    ~ScopedWrapperType ()
    {
        juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
    }

    JUCE_DECLARE_NON_COPYABLE (ScopedWrapperType)
    JUCE_DECLARE_NON_MOVEABLE (ScopedWrapperType)
};
} // namespace

TEST (ProcessorState, RoundTripRestoresEveryParameter)
{
    SynthHarness harness;
    auto& processor = harness.getProcessor ();
    setDistinctiveValues (processor);
    const auto saved = getValues (processor);
    const auto state = getState (processor);

    harness.setAllParametersToDefaults ();

    for (const auto& [id, value] : getValues (processor))
        ASSERT_GT (std::abs (value - saved.at (id)), 1.0e-3f) << id << " still has the saved value";

    setState (processor, state);
    expectValuesEqual (getValues (processor), saved);

    // A host reopening a project creates a new instance and recalls the state there.
    SynthHarness other;
    setState (other.getProcessor (), state);
    expectValuesEqual (getValues (other.getProcessor ()), saved);
}

TEST (ProcessorState, StateIsParametersXmlWithEveryParameter)
{
    SynthHarness harness;
    const auto state = getState (harness.getProcessor ());
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData (), static_cast<int> (state.getSize ()));
    ASSERT_NE (xml, nullptr);

    EXPECT_TRUE (xml->hasTagName ("Parameters")) << xml->getTagName ();
    EXPECT_EQ (xml->getIntAttribute (juzi::Parameters::outputVolumeStateVersionProperty),
               juzi::Parameters::outputVolumeStateVersion);

    for (const auto& id : juzi::test::getAllParameterIds (harness.getProcessor ()))
    {
        int count = 0;

        for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
            if (child->getStringAttribute ("id") == id)
            {
                ++count;
                EXPECT_TRUE (child->hasAttribute ("value")) << id;
            }

        EXPECT_EQ (count, 1) << id;
    }
}

TEST (ProcessorState, LegacyLinearOutputVolumeIsMigrated)
{
    SynthHarness harness;
    auto& processor = harness.getProcessor ();
    auto legacyState = processor.parameters.copyState ();
    legacyState.removeProperty (juzi::Parameters::outputVolumeStateVersionProperty, nullptr);
    auto volume = legacyState.getChildWithProperty ("id", juzi::Parameters::outputVolumeId);
    ASSERT_TRUE (volume.isValid ());

    for (const auto& [linearGain, expectedDb] : {std::pair{0.8f, -1.9f}, std::pair{0.0f, -60.0f}})
    {
        SCOPED_TRACE (linearGain);
        volume.setProperty ("value", linearGain, nullptr);
        auto xml = legacyState.createXml ();
        juce::MemoryBlock state;
        juce::AudioProcessor::copyXmlToBinary (*xml, state);

        setState (processor, state);

        EXPECT_NEAR (harness.getParameter (juzi::Parameters::outputVolumeId), expectedDb, 0.05f);
        legacyState.removeProperty (juzi::Parameters::outputVolumeStateVersionProperty, nullptr);
    }
}

TEST (ProcessorState, CurrentZeroDecibelsIsNotTreatedAsLegacySilence)
{
    SynthHarness source;
    source.setParameter (juzi::Parameters::outputVolumeId, 0.0f);
    const auto state = getState (source.getProcessor ());

    SynthHarness destination;
    setState (destination.getProcessor (), state);

    EXPECT_FLOAT_EQ (destination.getParameter (juzi::Parameters::outputVolumeId), 0.0f);
}

TEST (ProcessorState, RecallingAStateClearsThePresetSelection)
{
    SynthHarness harness;
    auto& presets = harness.getProcessor ().presetManager;
    ASSERT_TRUE (harness.loadFactoryPreset ("Pluck"));
    ASSERT_GE (presets.getCurrentIndex (), 0);

    // Even an unchanged state: the host's session, not the preset, now defines the sound.
    setState (harness.getProcessor (), getState (harness.getProcessor ()));

    EXPECT_EQ (presets.getCurrentIndex (), -1);
}

TEST (ProcessorState, GarbageEmptyOrWrongRootDataIsIgnored)
{
    SynthHarness harness;
    auto& processor = harness.getProcessor ();
    ASSERT_TRUE (harness.loadFactoryPreset ("Saw Pad"));
    const auto presetIndex = processor.presetManager.getCurrentIndex ();
    const auto before = getValues (processor);

    auto expectUnchanged = [&]
    {
        expectValuesEqual (getValues (processor), before);
        EXPECT_EQ (processor.presetManager.getCurrentIndex (), presetIndex);
    };

    {
        SCOPED_TRACE ("empty");
        processor.setStateInformation (nullptr, 0);
        expectUnchanged ();
    }

    {
        SCOPED_TRACE ("random bytes");
        juce::Random random (2024);

        for (const auto size : {1, 7, 8, 9, 64, 4096})
        {
            juce::MemoryBlock block (static_cast<size_t> (size));

            for (size_t i = 0; i < block.getSize (); ++i)
                block[i] = static_cast<char> (random.nextInt (256));

            setState (processor, block);
            expectUnchanged ();
        }
    }

    {
        SCOPED_TRACE ("plain XML text without the binary header");
        const juce::String text ("<Parameters><PARAM id=\"cutoff\" value=\"100.0\"/></Parameters>");
        processor.setStateInformation (text.toRawUTF8 (), static_cast<int> (text.getNumBytesAsUTF8 ()));
        expectUnchanged ();
    }

    {
        SCOPED_TRACE ("wrong root element");
        juce::XmlElement wrongRoot ("JuziPreset");
        auto* param = wrongRoot.createNewChildElement ("PARAM");
        param->setAttribute ("id", "cutoff");
        param->setAttribute ("value", 100.0);
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (wrongRoot, block);
        setState (processor, block);
        expectUnchanged ();
    }

    {
        SCOPED_TRACE ("truncated state");
        auto block = getState (processor);
        block.setSize (block.getSize () / 2);
        setState (processor, block);
        expectUnchanged ();
    }
}

TEST (ProcessorState, TheStandaloneWrapperIgnoresStateRecall)
{
    // By design: the standalone app would otherwise restore the last session on every launch
    // instead of starting on Init.
    juzi::test::TemporaryDirectory presetsFolder;
    std::unique_ptr<juzi::PluginProcessor> standalone;

    {
        ScopedWrapperType wrapperType (juce::AudioProcessor::wrapperType_Standalone);
        standalone = std::make_unique<juzi::PluginProcessor> ();
    }

    standalone->presetManager.setPresetsDirectory (presetsFolder.getFile ());
    ASSERT_EQ (standalone->wrapperType, juce::AudioProcessor::wrapperType_Standalone);
    const auto before = getValues (*standalone);
    const auto presetIndex = standalone->presetManager.getCurrentIndex ();

    SynthHarness session;
    setDistinctiveValues (session.getProcessor ());
    setState (*standalone, getState (session.getProcessor ()));

    expectValuesEqual (getValues (*standalone), before);
    EXPECT_EQ (standalone->presetManager.getCurrentIndex (), presetIndex);
}

TEST (ProcessorState, ParametersMissingFromStateResetToDefaults)
{
    SynthHarness harness;
    auto& parameters = harness.getProcessor ().parameters;
    harness.setParameter (juzi::Parameters::noiseLevelId, 0.7f);
    harness.setParameter (juzi::Parameters::cutoffId, 500.0f);

    auto state = parameters.copyState ();
    state.removeChild (state.getChildWithProperty ("id", juzi::Parameters::noiseLevelId), nullptr);

    ASSERT_TRUE (parameters.replaceState (state));
    const juce::RangedAudioParameter& noise = parameters.noiseLevel;
    EXPECT_FLOAT_EQ (noise.getValue (), noise.getDefaultValue ());
    EXPECT_NEAR (parameters.cutoff.get (), 500.0f, 1.0f);
}

TEST (ProcessorState, StateOfAnotherTypeIsRejected)
{
    SynthHarness harness;
    auto& parameters = harness.getProcessor ().parameters;
    harness.setParameter (juzi::Parameters::noiseLevelId, 0.7f);

    auto state = parameters.copyState ();
    juce::ValueTree foreign ("SomethingElse");
    for (const auto& child : state)
        foreign.appendChild (child.createCopy (), nullptr);
    foreign.getChildWithProperty ("id", juzi::Parameters::noiseLevelId).setProperty ("value", 0.1f, nullptr);

    EXPECT_FALSE (parameters.replaceState (foreign));
    EXPECT_NEAR (parameters.noiseLevel.get (), 0.7f, 1.0e-6f);
}

// A host may save the session on a worker thread while the editor loads a preset. Every snapshot must be
// entirely the old state or entirely the new one, never a mix of both.
TEST (ProcessorState, SnapshotsTakenDuringReplacementAreNeverMixed)
{
    SynthHarness harness;
    auto& processor = harness.getProcessor ();
    auto& parameters = processor.parameters;
    const auto& hostParameters = processor.getParameters ();
    auto* first = dynamic_cast<juce::RangedAudioParameter*> (hostParameters.getFirst ());
    auto* last = dynamic_cast<juce::RangedAudioParameter*> (hostParameters.getLast ());
    ASSERT_NE (first, nullptr);
    ASSERT_NE (last, nullptr);

    const auto stateA = parameters.copyState ();
    setDistinctiveValues (processor);
    const auto stateB = parameters.copyState ();

    const auto valueIn = [] (const juce::ValueTree& state, const juce::RangedAudioParameter& parameter)
    { return static_cast<float> (state.getChildWithProperty ("id", parameter.paramID).getProperty ("value")); };

    const auto isFromStateA = [&] (const juce::ValueTree& snapshot, const juce::RangedAudioParameter& parameter)
    {
        const auto value = valueIn (snapshot, parameter);
        return std::abs (value - valueIn (stateA, parameter)) < std::abs (value - valueIn (stateB, parameter));
    };
    ASSERT_TRUE (isFromStateA (stateA, *first) && isFromStateA (stateA, *last));
    ASSERT_FALSE (isFromStateA (stateB, *first) || isFromStateA (stateB, *last));

    constexpr int iterations = 300;
    std::thread loader (
        [&]
        {
            for (int i = 0; i < iterations; ++i)
                parameters.replaceState (i % 2 == 0 ? stateA : stateB);
        });

    int mixedSnapshots = 0;
    for (int i = 0; i < iterations; ++i)
    {
        const auto snapshot = parameters.copyState ();
        if (isFromStateA (snapshot, *first) != isFromStateA (snapshot, *last))
            ++mixedSnapshots;
    }

    loader.join ();
    EXPECT_EQ (mixedSnapshots, 0);
}
