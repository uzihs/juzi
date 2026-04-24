#include "../include/Parameters.h"

namespace juzi
{

juce::AudioProcessorValueTreeState::ParameterLayout Parameters::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const juce::String& id, const juce::String& name,
                               float min, float max, float defaultVal,
                               float step = 0.01f, float skew = 1.0f)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 2 }, name,
            juce::NormalisableRange<float> (min, max, step, skew), defaultVal));
    };

    auto addChoice = [&layout] (const juce::String& id, const juce::String& name,
                                const juce::StringArray& choices, int defaultIndex = 0)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 2 }, name, choices, defaultIndex));
    };

    addChoice (waveShapeId, "Wave Shape", waveShapeNames);

    for (auto i = 0; i < numAdsrs; ++i)
    {
        auto n = juce::String (i + 1);
        addFloat (attackId (i),  "Attack " + n,  0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        addFloat (decayId (i),   "Decay " + n,   0.01f, 5.0f, 0.1f, 0.01f, 0.3f);
        addFloat (sustainId (i), "Sustain " + n,  0.0f, 1.0f, 0.8f);
        addFloat (releaseId (i), "Release " + n, 0.01f, 5.0f, 0.3f, 0.01f, 0.3f);
    }

    addChoice (filterTypeId, "Filter Type", filterTypeNames);
    addFloat  (cutoffId, "Cutoff", 20.0f, 20000.0f, 20000.0f, 1.0f, 0.25f);

    for (auto i = 0; i < numLfos; ++i)
    {
        auto n = juce::String (i + 1);
        addFloat  (lfoRateId (i),  "LFO Rate " + n,  0.01f, 20.0f, 1.0f, 0.01f, 0.3f);
        addFloat  (lfoDepthId (i), "LFO Depth " + n,  0.0f,  1.0f, 0.5f);
        addChoice (lfoShapeId (i), "LFO Shape " + n, waveShapeNames);
    }

    for (auto i = 0; i < numModSources; ++i)
        for (auto d = 0; d < numModDests; ++d)
            addFloat (modId (i, d), modSourceNames[i] + " > " + modDestNames[d], -1.0f, 1.0f, 0.0f);

    return layout;
}

} // namespace juzi
