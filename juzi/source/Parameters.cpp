#include "../include/Parameters.h"

#include <cmath>
#include <stdexcept>

namespace juzi
{

namespace
{
juce::NormalisableRange<float> makeRange (float min, float max, float interval, float skew)
{
    const juce::NormalisableRange<float> mapping (min, max, 0.0f, skew);
    const auto stepsPerUnit = std::round (1.0f / interval);
    jassert (juce::approximatelyEqual (stepsPerUnit * interval, 1.0f));

    juce::NormalisableRange<float> range{
        min, max, [mapping] (float, float, float proportion) { return mapping.convertFrom0to1 (proportion); },
        [mapping] (float, float, float value) { return mapping.convertTo0to1 (value); },
        [stepsPerUnit] (float start, float end, float value)
        { return juce::jlimit (start, end, std::floor (value * stepsPerUnit + 0.5f) / stepsPerUnit); }};

    range.interval = interval;
    range.skew = skew;
    return range;
}

juce::AudioParameterFloat& addFloat (wolfsound::JuceParameterHolder::Builder& builder, const juce::String& id,
                                     const juce::String& name, float min, float max, float defaultValue,
                                     float interval = 0.01f, float skew = 1.0f)
{
    return builder.add<juce::AudioParameterFloat> (juce::ParameterID{id, 2}, name, makeRange (min, max, interval, skew),
                                                   defaultValue);
}

juce::AudioParameterFloat& addBipolarFloat (wolfsound::JuceParameterHolder::Builder& builder, const juce::String& id,
                                            const juce::String& name, float min, float max, float defaultValue)
{
    return builder.add<juce::AudioParameterFloat> (
        juce::ParameterID{id, 2}, name, makeRange (min, max, 0.01f, 1.0f), defaultValue,
        juce::AudioParameterFloatAttributes{}.withStringFromValueFunction (
            [] (float value, int) { return juce::String (std::abs (value) < 0.005f ? 0.0f : value, 2); }));
}

juce::AudioParameterChoice& addChoice (wolfsound::JuceParameterHolder::Builder& builder, const juce::String& id,
                                       const juce::String& name, const juce::StringArray& choices, int defaultIndex = 0)
{
    return builder.add<juce::AudioParameterChoice> (juce::ParameterID{id, 2}, name, choices, defaultIndex);
}

class StateWriter final : public wolfsound::JuceParameterVisitor
{
public:
    void visit (juce::AudioParameterBool& parameter) override { add (parameter, parameter.get ()); }
    void visit (juce::AudioParameterFloat& parameter) override { add (parameter, parameter.get ()); }
    void visit (juce::AudioParameterInt& parameter) override { add (parameter, parameter.get ()); }
    void visit (juce::AudioParameterChoice& parameter) override { add (parameter, parameter.getIndex ()); }

    juce::ValueTree state{Parameters::stateType};

private:
    template <typename ParameterType, typename ValueType> void add (ParameterType& parameter, ValueType value)
    {
        juce::ValueTree child ("PARAM");
        child.setProperty ("id", parameter.getParameterID (), nullptr);
        child.setProperty ("value", value, nullptr);
        state.addChild (child, -1, nullptr);
    }
};

class StateReader final : public wolfsound::JuceParameterVisitor
{
public:
    explicit StateReader (const juce::ValueTree& stateIn) : state (stateIn) {}

    void visit (juce::AudioParameterBool& parameter) override { apply (parameter); }
    void visit (juce::AudioParameterFloat& parameter) override { apply (parameter); }
    void visit (juce::AudioParameterInt& parameter) override { apply (parameter); }
    void visit (juce::AudioParameterChoice& parameter) override { apply (parameter); }

private:
    template <typename ParameterType> void apply (ParameterType& parameter)
    {
        const auto child = state.getChildWithProperty ("id", parameter.getParameterID ());
        if (!child.isValid () || !child.hasProperty ("value"))
        {
            parameter.setValueNotifyingHost (
                static_cast<juce::AudioProcessorParameter&> (parameter).getDefaultValue ());
            return;
        }

        const auto value = child.getProperty ("value").toString ().getDoubleValue ();
        if (std::isfinite (value))
            parameter.setValueNotifyingHost (parameter.convertTo0to1 (static_cast<float> (value)));
    }

    const juce::ValueTree& state;
};
} // namespace

Parameters::Parameters (wolfsound::JuceParameterHolder::Builder& builder)
    : oscs{{{&addChoice (builder, oscShapeId (0), "OSC 1 Shape", waveShapeNames),
             &addFloat (builder, oscLevelId (0), "OSC 1 Level", 0.0f, 1.0f, 1.0f)},
            {&addChoice (builder, oscShapeId (1), "OSC 2 Shape", waveShapeNames),
             &addFloat (builder, oscLevelId (1), "OSC 2 Level", 0.0f, 1.0f, 0.0f)}}},
      noiseLevel (addFloat (builder, noiseLevelId, "Noise Level", 0.0f, 1.0f, 0.0f)),
      outputVolume (builder.add<juce::AudioParameterFloat> (
          juce::ParameterID{outputVolumeId, 2}, "Output Volume",
          juce::NormalisableRange<float> (outputVolumeMinimumDb, 0.0f, 0.1f), juce::Decibels::gainToDecibels (0.8f),
          juce::AudioParameterFloatAttributes{}.withLabel (" dB"))),
      adsrs{{{&addFloat (builder, attackId (0), "Attack 1", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f),
              &addFloat (builder, decayId (0), "Decay 1", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f),
              &addFloat (builder, sustainId (0), "Sustain 1", 0.0f, 1.0f, 0.8f),
              &addFloat (builder, releaseId (0), "Release 1", 0.01f, 5.0f, 0.3f, 0.01f, 0.3f)},
             {&addFloat (builder, attackId (1), "Attack 2", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f),
              &addFloat (builder, decayId (1), "Decay 2", 0.01f, 5.0f, 0.1f, 0.01f, 0.3f),
              &addFloat (builder, sustainId (1), "Sustain 2", 0.0f, 1.0f, 0.8f),
              &addFloat (builder, releaseId (1), "Release 2", 0.01f, 5.0f, 0.3f, 0.01f, 0.3f)}}},
      filterType (addChoice (builder, filterTypeId, "Filter Type", filterTypeNames)),
      cutoff (addFloat (builder, cutoffId, "Cutoff", 20.0f, 20000.0f, 2000.0f, 1.0f, 0.25f)),
      lfos{{{&addFloat (builder, lfoRateId (0), "LFO Rate 1", 0.01f, 20.0f, 1.0f, 0.01f, 0.3f),
             &addFloat (builder, lfoDepthId (0), "LFO Depth 1", 0.0f, 1.0f, 0.5f),
             &addChoice (builder, lfoShapeId (0), "LFO Shape 1", waveShapeNames)},
            {&addFloat (builder, lfoRateId (1), "LFO Rate 2", 0.01f, 20.0f, 1.0f, 0.01f, 0.3f),
             &addFloat (builder, lfoDepthId (1), "LFO Depth 2", 0.0f, 1.0f, 0.5f),
             &addChoice (builder, lfoShapeId (1), "LFO Shape 2", waveShapeNames)}}},
      mod{{{&addBipolarFloat (builder, modId (0, 0), "ADSR1 > VCA", -1.0f, 1.0f, 0.0f),
            &addBipolarFloat (builder, modId (0, 1), "ADSR1 > Filter", -1.0f, 1.0f, 0.0f)},
           {&addBipolarFloat (builder, modId (1, 0), "ADSR2 > VCA", -1.0f, 1.0f, 0.0f),
            &addBipolarFloat (builder, modId (1, 1), "ADSR2 > Filter", -1.0f, 1.0f, 0.0f)},
           {&addBipolarFloat (builder, modId (2, 0), "LFO1 > VCA", -1.0f, 1.0f, 0.0f),
            &addBipolarFloat (builder, modId (2, 1), "LFO1 > Filter", -1.0f, 1.0f, 0.0f)},
           {&addBipolarFloat (builder, modId (3, 0), "LFO2 > VCA", -1.0f, 1.0f, 0.0f),
            &addBipolarFloat (builder, modId (3, 1), "LFO2 > Filter", -1.0f, 1.0f, 0.0f)}}}
{
}

juce::RangedAudioParameter& Parameters::getParameter (juce::AudioProcessor& processor, juce::StringRef parameterId)
{
    for (auto* parameter : processor.getParameters ())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
            withId != nullptr && withId->paramID == parameterId)
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                return *ranged;

    jassertfalse;
    throw std::invalid_argument ("Unknown parameter: " + juce::String (parameterId).toStdString ());
}

juce::ValueTree Parameters::createState (wolfsound::JuceParameterHolder& parameters)
{
    StateWriter writer;
    parameters.accept (writer);
    markOutputVolumeStateCurrent (writer.state);
    return writer.state;
}

void Parameters::applyState (wolfsound::JuceParameterHolder& parameters, const juce::ValueTree& source)
{
    auto state = source.createCopy ();
    migrateLegacyOutputVolumeState (state);
    StateReader reader (state);
    parameters.accept (reader);
}

void Parameters::markOutputVolumeStateCurrent (juce::ValueTree& state)
{
    if (state.isValid ())
        state.setProperty (outputVolumeStateVersionProperty, outputVolumeStateVersion, nullptr);
}

void Parameters::migrateLegacyOutputVolumeState (juce::ValueTree& state)
{
    if (!state.isValid () ||
        static_cast<int> (state.getProperty (outputVolumeStateVersionProperty, 0)) >= outputVolumeStateVersion)
        return;

    auto volume = state.getChildWithProperty ("id", outputVolumeId);
    if (volume.isValid () && volume.hasProperty ("value"))
    {
        const auto linearGain = juce::jlimit (0.0f, 1.0f, volume.getProperty ("value").toString ().getFloatValue ());
        const auto decibels = juce::Decibels::gainToDecibels (linearGain, outputVolumeMinimumDb);
        volume.setProperty ("value", juce::jlimit (outputVolumeMinimumDb, 0.0f, decibels), nullptr);
    }

    markOutputVolumeStateCurrent (state);
}

} // namespace juzi
