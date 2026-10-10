#include "../include/Parameters.h"
#include <cmath>

namespace juzi
{

namespace
{
// Snaps with a single rounding step so that values such as 1.0 and 0.1 are exact. JUCE's default
// snapping (start + interval * n) may be contracted into a fused multiply-add (e.g. by clang on
// Apple Silicon), which turns 1.0 into 0.99999994 and keeps a fully modulated VCA from closing.
juce::NormalisableRange<float> makeRange (float min, float max, float interval, float skew)
{
    const auto stepsPerUnit = std::round (1.0f / interval);

    juce::NormalisableRange<float> range {
        min, max,
        [skew] (float start, float end, float proportion)
        {
            if (! juce::exactlyEqual (skew, 1.0f) && proportion > 0.0f)
                proportion = std::exp (std::log (proportion) / skew);

            return start + (end - start) * proportion;
        },
        [skew] (float start, float end, float value)
        {
            const auto proportion = juce::jlimit (0.0f, 1.0f, (value - start) / (end - start));
            return juce::exactlyEqual (skew, 1.0f) ? proportion : std::pow (proportion, skew);
        },
        [stepsPerUnit] (float start, float end, float value)
        {
            return juce::jlimit (start, end, std::round (value * stepsPerUnit) / stepsPerUnit);
        }
    };

    range.interval = interval;
    range.skew = skew;
    return range;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout Parameters::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const juce::String& id, const juce::String& name,
                               float min, float max, float defaultVal,
                               float step = 0.01f, float skew = 1.0f)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 2 }, name,
            makeRange (min, max, step, skew), defaultVal));
    };

    auto addBipolarFloat = [&layout] (const juce::String& id, const juce::String& name,
                                      float min, float max, float defaultVal,
                                      float step = 0.01f, float skew = 1.0f)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 2 }, name,
            makeRange (min, max, step, skew), defaultVal,
            juce::AudioParameterFloatAttributes{}.withStringFromValueFunction (
                [] (float v, int) { return juce::String (std::abs (v) < 0.005f ? 0.0f : v, 2); })));
    };

    auto addChoice = [&layout] (const juce::String& id, const juce::String& name,
                                const juce::StringArray& choices, int defaultIndex = 0)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 2 }, name, choices, defaultIndex));
    };

    static constexpr std::array<float, numOscs> oscDefaultLevels { 1.0f, 0.0f };
    for (auto i = 0; i < static_cast<int> (numOscs); ++i)
    {
        auto n = juce::String (i + 1);
        addChoice (oscShapeId (i), "OSC " + n + " Shape", waveShapeNames);
        addFloat  (oscLevelId (i), "OSC " + n + " Level", 0.0f, 1.0f, oscDefaultLevels[static_cast<size_t> (i)]);
    }
    addFloat  (noiseLevelId,    "Noise Level",    0.0f, 1.0f, 0.0f);
    addFloat  (outputVolumeId,  "Output Volume",  0.0f, 1.0f, 0.8f);

    for (auto i = 0; i < numAdsrs; ++i)
    {
        auto n = juce::String (i + 1);
        addFloat (attackId (i),  "Attack " + n,  0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        addFloat (decayId (i),   "Decay " + n,   0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        addFloat (sustainId (i), "Sustain " + n,  0.0f, 1.0f, 0.8f);
        addFloat (releaseId (i), "Release " + n, 0.01f, 5.0f, 0.3f, 0.01f, 0.3f);
    }

    addChoice (filterTypeId, "Filter Type", filterTypeNames);
    addFloat  (cutoffId, "Cutoff", 20.0f, 20000.0f, 2000.0f, 1.0f, 0.25f);

    for (auto i = 0; i < numLfos; ++i)
    {
        auto n = juce::String (i + 1);
        addFloat  (lfoRateId (i),  "LFO Rate " + n,  0.01f, 20.0f, 1.0f, 0.01f, 0.3f);
        addFloat  (lfoDepthId (i), "LFO Depth " + n,  0.0f,  1.0f, 0.5f);
        addChoice (lfoShapeId (i), "LFO Shape " + n, waveShapeNames);
    }

    for (auto i = 0; i < numModSources; ++i)
        for (auto d = 0; d < numModDests; ++d)
            addBipolarFloat (modId (i, d), modSourceNames[i] + " > " + modDestNames[d], -1.0f, 1.0f, 0.0f);

    return layout;
}

} // namespace juzi
