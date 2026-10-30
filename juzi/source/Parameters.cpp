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
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout Parameters::createParameterLayout ()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const juce::String& id, const juce::String& name, float min, float max, float defaultVal,
                               float step = 0.01f, float skew = 1.0f)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID{id, 2}, name,
                                                                 makeRange (min, max, step, skew), defaultVal));
    };

    auto addBipolarFloat = [&layout] (const juce::String& id, const juce::String& name, float min, float max,
                                      float defaultVal, int versionHint)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID{id, versionHint}, name, makeRange (min, max, 0.01f, 1.0f), defaultVal,
            juce::AudioParameterFloatAttributes{}.withStringFromValueFunction (
                [] (float v, int) { return juce::String (std::abs (v) < 0.005f ? 0.0f : v, 2); })));
    };

    auto addChoice = [&layout] (const juce::String& id, const juce::String& name, const juce::StringArray& choices,
                                int defaultIndex = 0) {
        layout.add (
            std::make_unique<juce::AudioParameterChoice> (juce::ParameterID{id, 2}, name, choices, defaultIndex));
    };

    static constexpr std::array<float, numOscs> oscDefaultLevels{1.0f, 0.0f};
    for (auto i = 0; i < static_cast<int> (numOscs); ++i)
    {
        auto n = juce::String (i + 1);
        addChoice (oscShapeId (i), "OSC " + n + " Shape", waveShapeNames);
        addFloat (oscLevelId (i), "OSC " + n + " Level", 0.0f, 1.0f, oscDefaultLevels[static_cast<size_t> (i)]);
    }
    addFloat (noiseLevelId, "Noise Level", 0.0f, 1.0f, 0.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID{outputVolumeId, 2}, "Output Volume",
        juce::NormalisableRange<float> (outputVolumeMinimumDb, 0.0f, 0.1f), juce::Decibels::gainToDecibels (0.8f),
        juce::AudioParameterFloatAttributes{}.withLabel (" dB")));

    for (auto i = 0; i < numAdsrs; ++i)
    {
        auto n = juce::String (i + 1);
        addFloat (attackId (i), "Attack " + n, 0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        addFloat (decayId (i), "Decay " + n, 0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        addFloat (sustainId (i), "Sustain " + n, 0.0f, 1.0f, 0.8f);
        addFloat (releaseId (i), "Release " + n, 0.01f, 5.0f, 0.3f, 0.01f, 0.3f);
    }

    addChoice (filterTypeId, "Filter Type", filterTypeNames);
    addFloat (cutoffId, "Cutoff", 20.0f, 20000.0f, 2000.0f, 1.0f, 0.25f);

    for (auto i = 0; i < numLfos; ++i)
    {
        auto n = juce::String (i + 1);
        addFloat (lfoRateId (i), "LFO Rate " + n, 0.01f, 20.0f, 1.0f, 0.01f, 0.3f);
        addFloat (lfoDepthId (i), "LFO Depth " + n, 0.0f, 1.0f, 0.5f);
        addChoice (lfoShapeId (i), "LFO Shape " + n, waveShapeNames);
    }

    for (auto i = 0; i < numModSources; ++i)
    {
        // Parameters added after the first release take a higher version hint, so hosts keep
        // the existing parameters' indices (and their automation).
        const auto versionHint = modSources[static_cast<size_t> (i)].type == ModSourceType::ModWheel ? 3 : 2;
        for (auto d = 0; d < numModDests; ++d)
            addBipolarFloat (modId (i, d), modSourceNames[i] + " > " + modDestNames[d], -1.0f, 1.0f, 0.0f, versionHint);
    }

    return layout;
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
