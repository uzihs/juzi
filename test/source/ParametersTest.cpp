#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/SynthHarness.h"

#include <set>
#include <vector>

// The parameter list is a contract with hosts and saved sessions: IDs, order, ranges and
// defaults must not change by accident. If a change here is intentional, update the golden
// table below in the same pull request and explain the migration in its description.

namespace
{
struct ExpectedFloat
{
    const char* id;
    const char* name;
    float minimum, maximum, defaultValue, interval, skew;
};

struct ExpectedChoice
{
    const char* id;
    const char* name;
    std::vector<juce::String> choices;
    int defaultIndex;
};

const std::vector<juce::String> expectedOrder{
    "oscShape1",     "oscLevel1",        "oscShape2",        "oscLevel2",
    "noiseLevel",    "outputVolume",     "attack1",          "decay1",
    "sustain1",      "release1",         "attack2",          "decay2",
    "sustain2",      "release2",         "filterType",       "cutoff",
    "lfoRate1",      "lfoDepth1",        "lfoShape1",        "lfoRate2",
    "lfoDepth2",     "lfoShape2",        "modADSR1ToVCA",    "modADSR1ToFilter",
    "modADSR2ToVCA", "modADSR2ToFilter", "modLFO1ToVCA",     "modLFO1ToFilter",
    "modLFO2ToVCA",  "modLFO2ToFilter",  "modModWheelToVCA", "modModWheelToFilter",
};

const std::vector<ExpectedFloat> expectedFloats{
    {"oscLevel1", "OSC 1 Level", 0.0f, 1.0f, 1.0f, 0.01f, 1.0f},
    {"oscLevel2", "OSC 2 Level", 0.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"noiseLevel", "Noise Level", 0.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"outputVolume", "Output Volume", -60.0f, 0.0f, juce::Decibels::gainToDecibels (0.8f), 0.1f, 1.0f},
    {"attack1", "Attack 1", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f},
    {"decay1", "Decay 1", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f},
    {"sustain1", "Sustain 1", 0.0f, 1.0f, 0.8f, 0.01f, 1.0f},
    {"release1", "Release 1", 0.01f, 5.0f, 0.3f, 0.01f, 0.3f},
    {"attack2", "Attack 2", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f},
    {"decay2", "Decay 2", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f},
    {"sustain2", "Sustain 2", 0.0f, 1.0f, 0.8f, 0.01f, 1.0f},
    {"release2", "Release 2", 0.01f, 5.0f, 0.3f, 0.01f, 0.3f},
    {"cutoff", "Cutoff", 20.0f, 20000.0f, 2000.0f, 1.0f, 0.25f},
    {"lfoRate1", "LFO Rate 1", 0.01f, 20.0f, 1.0f, 0.01f, 0.3f},
    {"lfoDepth1", "LFO Depth 1", 0.0f, 1.0f, 0.5f, 0.01f, 1.0f},
    {"lfoRate2", "LFO Rate 2", 0.01f, 20.0f, 1.0f, 0.01f, 0.3f},
    {"lfoDepth2", "LFO Depth 2", 0.0f, 1.0f, 0.5f, 0.01f, 1.0f},
    {"modADSR1ToVCA", "ADSR1 > VCA", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modADSR1ToFilter", "ADSR1 > Filter", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modADSR2ToVCA", "ADSR2 > VCA", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modADSR2ToFilter", "ADSR2 > Filter", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modLFO1ToVCA", "LFO1 > VCA", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modLFO1ToFilter", "LFO1 > Filter", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modLFO2ToVCA", "LFO2 > VCA", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modLFO2ToFilter", "LFO2 > Filter", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modModWheelToVCA", "ModWheel > VCA", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
    {"modModWheelToFilter", "ModWheel > Filter", -1.0f, 1.0f, 0.0f, 0.01f, 1.0f},
};

const std::vector<juce::String> shapes{"Sine", "Saw", "Square", "Triangle"};

const std::vector<ExpectedChoice> expectedChoices{
    {"oscShape1", "OSC 1 Shape", shapes, 0},
    {"oscShape2", "OSC 2 Shape", shapes, 0},
    {"filterType", "Filter Type", {"Off", "Low Pass", "High Pass", "Band Pass"}, 0},
    {"lfoShape1", "LFO Shape 1", shapes, 0},
    {"lfoShape2", "LFO Shape 2", shapes, 0},
};

class Parameters : public ::testing::Test
{
protected:
    juce::RangedAudioParameter& get (const juce::String& id)
    {
        auto* parameter = juzi::test::findParameter (harness.getProcessor (), id);

        if (parameter == nullptr)
            throw std::runtime_error (("Missing parameter " + id).toStdString ());

        return *parameter;
    }

    juzi::test::SynthHarness harness;
};
} // namespace

TEST_F (Parameters, IdsAndOrderMatchTheGoldenList)
{
    const auto ids = juzi::test::getAllParameterIds (harness.getProcessor ());
    ASSERT_EQ (static_cast<size_t> (ids.size ()), expectedOrder.size ());

    for (size_t i = 0; i < expectedOrder.size (); ++i)
        EXPECT_EQ (ids[static_cast<int> (i)], expectedOrder[i]) << "position " << i;
}

TEST_F (Parameters, EveryParameterIsCoveredByTheGoldenTables)
{
    EXPECT_EQ (expectedFloats.size () + expectedChoices.size (), expectedOrder.size ());
}

TEST_F (Parameters, FloatRangesDefaultsAndNamesAreUnchanged)
{
    for (const auto& expected : expectedFloats)
    {
        SCOPED_TRACE (expected.id);
        auto* parameter = dynamic_cast<juce::AudioParameterFloat*> (&get (expected.id));
        ASSERT_NE (parameter, nullptr) << "not a float parameter";

        const auto& range = parameter->getNormalisableRange ();
        EXPECT_EQ (parameter->getName (100), juce::String (expected.name));
        EXPECT_FLOAT_EQ (range.start, expected.minimum);
        EXPECT_FLOAT_EQ (range.end, expected.maximum);
        EXPECT_FLOAT_EQ (range.interval, expected.interval);
        EXPECT_FLOAT_EQ (range.skew, expected.skew);
        const auto defaultValue = static_cast<juce::AudioProcessorParameter&> (*parameter).getDefaultValue ();
        const auto expectedDefault = range.snapToLegalValue (expected.defaultValue);
        EXPECT_NEAR (parameter->convertFrom0to1 (defaultValue), expectedDefault, 1.0e-4f);
    }
}

TEST_F (Parameters, ChoicesDefaultsAndNamesAreUnchanged)
{
    for (const auto& expected : expectedChoices)
    {
        SCOPED_TRACE (expected.id);
        auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (&get (expected.id));
        ASSERT_NE (parameter, nullptr) << "not a choice parameter";

        EXPECT_EQ (parameter->getName (100), juce::String (expected.name));
        ASSERT_EQ (static_cast<size_t> (parameter->choices.size ()), expected.choices.size ());

        for (size_t i = 0; i < expected.choices.size (); ++i)
            EXPECT_EQ (parameter->choices[static_cast<int> (i)], expected.choices[i]);

        const auto defaultValue = static_cast<juce::AudioProcessorParameter&> (*parameter).getDefaultValue ();
        EXPECT_EQ (juce::roundToInt (parameter->convertFrom0to1 (defaultValue)), expected.defaultIndex);
    }
}

TEST_F (Parameters, EachParameterKeepsTheVersionHintOfItsRelease)
{
    // Raise the hint for parameters added in a new release; never change existing ones.
    const std::set<juce::String> addedInVersionHintThree{"modModWheelToVCA", "modModWheelToFilter"};
    for (auto* parameter : harness.getProcessor ().getParameters ())
    {
        const auto& id = dynamic_cast<juce::AudioProcessorParameterWithID&> (*parameter).paramID;
        EXPECT_EQ (parameter->getVersionHint (), addedInVersionHintThree.contains (id) ? 3 : 2) << id;
    }
}

TEST_F (Parameters, IdsAndNamesAreUnique)
{
    std::set<juce::String> ids, names;

    for (auto* parameter : harness.getProcessor ().getParameters ())
    {
        auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
        ASSERT_NE (withId, nullptr);
        EXPECT_TRUE (ids.insert (withId->paramID).second) << "duplicate id " << withId->paramID;
        EXPECT_TRUE (names.insert (withId->getName (100)).second) << "duplicate name " << withId->getName (100);
        EXPECT_TRUE (withId->getName (100).isNotEmpty ());
    }
}

TEST_F (Parameters, ParametersStructBindsEveryParameter)
{
    auto& processor = harness.getProcessor ();
    auto& p = processor.parameters;

    for (int i = 0; i < static_cast<int> (juzi::numOscs); ++i)
    {
        EXPECT_EQ (p.oscs[static_cast<size_t> (i)].shape,
                   juzi::test::findParameter (processor, juzi::Parameters::oscShapeId (i)));
        EXPECT_EQ (p.oscs[static_cast<size_t> (i)].level,
                   juzi::test::findParameter (processor, juzi::Parameters::oscLevelId (i)));
    }

    for (int i = 0; i < juzi::numAdsrs; ++i)
    {
        const auto& adsr = p.adsrs[static_cast<size_t> (i)];
        EXPECT_EQ (adsr.attack, juzi::test::findParameter (processor, juzi::Parameters::attackId (i)));
        EXPECT_EQ (adsr.decay, juzi::test::findParameter (processor, juzi::Parameters::decayId (i)));
        EXPECT_EQ (adsr.sustain, juzi::test::findParameter (processor, juzi::Parameters::sustainId (i)));
        EXPECT_EQ (adsr.release, juzi::test::findParameter (processor, juzi::Parameters::releaseId (i)));
    }

    for (int i = 0; i < juzi::numLfos; ++i)
    {
        const auto& lfo = p.lfos[static_cast<size_t> (i)];
        EXPECT_EQ (lfo.rate, juzi::test::findParameter (processor, juzi::Parameters::lfoRateId (i)));
        EXPECT_EQ (lfo.depth, juzi::test::findParameter (processor, juzi::Parameters::lfoDepthId (i)));
        EXPECT_EQ (lfo.shape, juzi::test::findParameter (processor, juzi::Parameters::lfoShapeId (i)));
    }

    for (int s = 0; s < juzi::numModSources; ++s)
        for (int d = 0; d < juzi::numModDests; ++d)
            EXPECT_EQ (p.mod[static_cast<size_t> (s)][static_cast<size_t> (d)],
                       juzi::test::findParameter (processor, juzi::Parameters::modId (s, d)));

    EXPECT_EQ (&p.filterType, juzi::test::findParameter (processor, juzi::Parameters::filterTypeId));
    EXPECT_EQ (&p.cutoff, juzi::test::findParameter (processor, juzi::Parameters::cutoffId));
    EXPECT_EQ (&p.noiseLevel, juzi::test::findParameter (processor, juzi::Parameters::noiseLevelId));
    EXPECT_EQ (&p.outputVolume, juzi::test::findParameter (processor, juzi::Parameters::outputVolumeId));
}

TEST_F (Parameters, AdsrSnapshotReflectsCurrentValues)
{
    harness.setParameter ("attack1", 1.5f);
    harness.setParameter ("decay1", 0.25f);
    harness.setParameter ("sustain1", 0.4f);
    harness.setParameter ("release1", 2.0f);

    const auto adsr = harness.getProcessor ().parameters.adsrs[0].get ();
    EXPECT_FLOAT_EQ (adsr.attack, 1.5f);
    EXPECT_FLOAT_EQ (adsr.decay, 0.25f);
    EXPECT_FLOAT_EQ (adsr.sustain, 0.4f);
    EXPECT_FLOAT_EQ (adsr.release, 2.0f);
}

TEST_F (Parameters, ValuesSnapToTheirStepSize)
{
    harness.setParameter ("cutoff", 1234.4f);
    EXPECT_FLOAT_EQ (harness.getParameter ("cutoff"), 1234.0f);

    harness.setParameter ("attack1", 0.123f);
    EXPECT_NEAR (harness.getParameter ("attack1"), 0.12f, 1.0e-5f);
}

TEST_F (Parameters, TextConversionRoundTrips)
{
    for (auto* parameter : harness.getProcessor ().getParameters ())
    {
        for (auto normalised : {0.0f, 0.1f, 0.33f, 0.5f, 0.77f, 1.0f})
        {
            const auto text = parameter->getText (normalised, 64);
            EXPECT_TRUE (text.isNotEmpty ());

            const auto roundTrip = parameter->getValueForText (text);
            const auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
            ASSERT_NE (ranged, nullptr);

            // The text is rounded for display, so compare the plain values within a step or 1 %.
            const auto expected = ranged->convertFrom0to1 (normalised);
            const auto actual = ranged->convertFrom0to1 (roundTrip);
            const auto tolerance =
                std::max ({ranged->getNormalisableRange ().interval, std::abs (expected) * 0.01f, 0.01f});
            EXPECT_NEAR (actual, expected, tolerance) << parameter->getName (100) << " text \"" << text << "\"";
        }
    }
}

TEST_F (Parameters, ModulationAmountsDisplayTwoDecimalsWithoutNegativeZero)
{
    auto& amount = get ("modLFO1ToFilter");

    EXPECT_EQ (amount.getText (amount.convertTo0to1 (0.0f), 64), "0.00");
    EXPECT_EQ (amount.getText (amount.convertTo0to1 (-0.004f), 64), "0.00");
    EXPECT_EQ (amount.getText (amount.convertTo0to1 (-0.5f), 64), "-0.50");
    EXPECT_EQ (amount.getText (amount.convertTo0to1 (1.0f), 64), "1.00");
}

TEST_F (Parameters, ChoiceTextShowsOptionNames)
{
    auto& filterType = get ("filterType");
    EXPECT_EQ (filterType.getText (filterType.convertTo0to1 (2.0f), 64), "High Pass");
    EXPECT_FLOAT_EQ (filterType.convertFrom0to1 (filterType.getValueForText ("Band Pass")), 3.0f);
}
