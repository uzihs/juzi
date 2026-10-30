#include "../include/Parameters.h"
#include <cmath>

namespace juzi
{

namespace
{
// JUCE's default snapping (start + interval * n) may be contracted into a fused multiply-add
// (e.g. by clang on Apple Silicon), which snaps 1.0 to 0.99999994 and keeps a fully modulated
// VCA from closing. Snapping with a single division yields the float nearest to each step.
// Requires 1 / interval to be a whole number.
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

juce::AudioParameterFloat& addFloat (JuceParameterHolder::Builder& builder, const juce::String& id,
                                     const juce::String& name, float min, float max, float defaultVal,
                                     float step = 0.01f, float skew = 1.0f)
{
    return builder.add<juce::AudioParameterFloat> (juce::ParameterID{id, 2}, name, makeRange (min, max, step, skew),
                                                   defaultVal);
}

juce::AudioParameterFloat& addBipolarFloat (JuceParameterHolder::Builder& builder, const juce::String& id,
                                            const juce::String& name, float min, float max, float defaultVal,
                                            int versionHint)
{
    return builder.add<juce::AudioParameterFloat> (
        juce::ParameterID{id, versionHint}, name, makeRange (min, max, 0.01f, 1.0f), defaultVal,
        juce::AudioParameterFloatAttributes{}.withStringFromValueFunction (
            [] (float v, int) { return juce::String (std::abs (v) < 0.005f ? 0.0f : v, 2); }));
}

juce::AudioParameterChoice& addChoice (JuceParameterHolder::Builder& builder, const juce::String& id,
                                       const juce::String& name, const juce::StringArray& choices, int defaultIndex = 0)
{
    return builder.add<juce::AudioParameterChoice> (juce::ParameterID{id, 2}, name, choices, defaultIndex);
}

constexpr auto paramTag = "PARAM";
constexpr auto idProperty = "id";
constexpr auto valueProperty = "value";

// Every JUCE parameter class is ranged, so plain (denormalised) values are serialised uniformly.
class RangedParameterVisitor : public JuceParameterVisitor
{
public:
    void visit (juce::AudioParameterBool& p) override { visitRanged (p); }
    void visit (juce::AudioParameterFloat& p) override { visitRanged (p); }
    void visit (juce::AudioParameterInt& p) override { visitRanged (p); }
    void visit (juce::AudioParameterChoice& p) override { visitRanged (p); }

protected:
    virtual void visitRanged (juce::RangedAudioParameter&) = 0;
};

class StateWriter final : public RangedParameterVisitor
{
public:
    explicit StateWriter (juce::ValueTree& s) : state (s) {}

private:
    void visitRanged (juce::RangedAudioParameter& parameter) override
    {
        juce::ValueTree child (paramTag);
        child.setProperty (idProperty, parameter.getParameterID (), nullptr);
        child.setProperty (valueProperty, parameter.convertFrom0to1 (parameter.getValue ()), nullptr);
        state.appendChild (child, nullptr);
    }

    juce::ValueTree& state;
};

class StateReader final : public RangedParameterVisitor
{
public:
    explicit StateReader (const juce::ValueTree& s) : state (s) {}

private:
    void visitRanged (juce::RangedAudioParameter& parameter) override
    {
        const auto child = state.getChildWithProperty (idProperty, parameter.getParameterID ());
        const auto newValue = child.hasProperty (valueProperty)
                                  ? parameter.convertTo0to1 (static_cast<float> (child.getProperty (valueProperty)))
                                  : parameter.getDefaultValue ();

        if (!juce::exactlyEqual (newValue, parameter.getValue ()))
            parameter.setValueNotifyingHost (newValue);
    }

    const juce::ValueTree& state;
};

void markOutputVolumeStateCurrent (juce::ValueTree& state)
{
    state.setProperty (Parameters::outputVolumeStateVersionProperty, Parameters::outputVolumeStateVersion, nullptr);
}

// Output volume used to be stored as linear gain; it is now in decibels.
void migrateLegacyOutputVolumeState (juce::ValueTree& state)
{
    if (static_cast<int> (state.getProperty (Parameters::outputVolumeStateVersionProperty, 0)) >=
        Parameters::outputVolumeStateVersion)
        return;

    auto volume = state.getChildWithProperty (idProperty, Parameters::outputVolumeId);
    if (volume.isValid () && volume.hasProperty (valueProperty))
    {
        const auto linearGain =
            juce::jlimit (0.0f, 1.0f, volume.getProperty (valueProperty).toString ().getFloatValue ());
        const auto decibels = juce::Decibels::gainToDecibels (linearGain, Parameters::outputVolumeMinimumDb);
        volume.setProperty (valueProperty, juce::jlimit (Parameters::outputVolumeMinimumDb, 0.0f, decibels), nullptr);
    }

    markOutputVolumeStateCurrent (state);
}
} // namespace

Parameters::Parameters (juce::AudioProcessor& processor) : Parameters (processor, Builder{}) {}

Parameters::Parameters (juce::AudioProcessor& processor, Builder builder)
    : oscs (addOscs (builder)), noiseLevel (addFloat (builder, noiseLevelId, "Noise Level", 0.0f, 1.0f, 0.0f)),
      outputVolume (builder.add<juce::AudioParameterFloat> (
          juce::ParameterID{outputVolumeId, 2}, "Output Volume",
          juce::NormalisableRange<float> (outputVolumeMinimumDb, 0.0f, 0.1f), juce::Decibels::gainToDecibels (0.8f),
          juce::AudioParameterFloatAttributes{}.withLabel (" dB"))),
      adsrs (addAdsrs (builder)), filterType (addChoice (builder, filterTypeId, "Filter Type", filterTypeNames)),
      cutoff (addFloat (builder, cutoffId, "Cutoff", 20.0f, 20000.0f, 2000.0f, 1.0f, 0.25f)), lfos (addLfos (builder)),
      mod (addModMatrix (builder)), holder (std::move (builder).build (processor))
{
}

std::array<Parameters::OscParams, numOscs> Parameters::addOscs (Builder& builder)
{
    static constexpr std::array<float, numOscs> oscDefaultLevels{1.0f, 0.0f};
    std::array<OscParams, numOscs> result;

    for (auto i = 0; i < static_cast<int> (numOscs); ++i)
    {
        auto n = juce::String (i + 1);
        auto& osc = result[static_cast<size_t> (i)];
        osc.shape = &addChoice (builder, oscShapeId (i), "OSC " + n + " Shape", waveShapeNames);
        osc.level = &addFloat (builder, oscLevelId (i), "OSC " + n + " Level", 0.0f, 1.0f,
                               oscDefaultLevels[static_cast<size_t> (i)]);
    }

    return result;
}

std::array<Parameters::Adsr, numAdsrs> Parameters::addAdsrs (Builder& builder)
{
    std::array<Adsr, numAdsrs> result;

    for (auto i = 0; i < numAdsrs; ++i)
    {
        auto n = juce::String (i + 1);
        auto& adsr = result[static_cast<size_t> (i)];
        adsr.attack = &addFloat (builder, attackId (i), "Attack " + n, 0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        adsr.decay = &addFloat (builder, decayId (i), "Decay " + n, 0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        adsr.sustain = &addFloat (builder, sustainId (i), "Sustain " + n, 0.0f, 1.0f, 0.8f);
        adsr.release = &addFloat (builder, releaseId (i), "Release " + n, 0.01f, 5.0f, 0.3f, 0.01f, 0.3f);
    }

    return result;
}

std::array<Parameters::Lfo, numLfos> Parameters::addLfos (Builder& builder)
{
    std::array<Lfo, numLfos> result;

    for (auto i = 0; i < numLfos; ++i)
    {
        auto n = juce::String (i + 1);
        auto& lfo = result[static_cast<size_t> (i)];
        lfo.rate = &addFloat (builder, lfoRateId (i), "LFO Rate " + n, 0.01f, 20.0f, 1.0f, 0.01f, 0.3f);
        lfo.depth = &addFloat (builder, lfoDepthId (i), "LFO Depth " + n, 0.0f, 1.0f, 0.5f);
        lfo.shape = &addChoice (builder, lfoShapeId (i), "LFO Shape " + n, waveShapeNames);
    }

    return result;
}

std::array<std::array<juce::AudioParameterFloat*, numModDests>, numModSources>
Parameters::addModMatrix (Builder& builder)
{
    std::array<std::array<juce::AudioParameterFloat*, numModDests>, numModSources> result{};

    for (auto s = 0; s < numModSources; ++s)
    {
        // Parameters added after the first release take a higher version hint, so hosts keep
        // the existing parameters' indices (and their automation).
        const auto versionHint = modSources[static_cast<size_t> (s)].type == ModSourceType::ModWheel ? 3 : 2;
        for (auto d = 0; d < numModDests; ++d)
            result[static_cast<size_t> (s)][static_cast<size_t> (d)] = &addBipolarFloat (
                builder, modId (s, d), modSourceNames[s] + " > " + modDestNames[d], -1.0f, 1.0f, 0.0f, versionHint);
    }

    return result;
}

juce::ValueTree Parameters::copyState () const
{
    juce::ValueTree state (stateType);
    StateWriter writer (state);
    {
        const juce::ScopedLock lock (stateLock);
        holder.accept (writer);
    }
    markOutputVolumeStateCurrent (state);
    return state;
}

bool Parameters::replaceState (const juce::ValueTree& state)
{
    if (!state.hasType (stateType))
        return false;

    auto migrated = state.createCopy ();
    migrateLegacyOutputVolumeState (migrated);
    StateReader reader (migrated);
    const juce::ScopedLock lock (stateLock);
    holder.accept (reader);
    return true;
}

} // namespace juzi
