#include "../include/Parameters.h"

namespace juzi
{

juce::AudioProcessorValueTreeState::ParameterLayout Parameters::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { waveShapeId, 1 }, "Wave Shape",
        waveShapeNames, 0));

    for (auto i = 0; i < numAdsrs; ++i)
    {
        auto n = juce::String (i + 1);

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { attackId (i), 2 }, "Attack " + n,
            juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.1f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { decayId (i), 2 }, "Decay " + n,
            juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.1f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { sustainId (i), 2 }, "Sustain " + n,
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { releaseId (i), 2 }, "Release " + n,
            juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.3f));
    }

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { filterTypeId, 1 }, "Filter Type",
        filterTypeNames, 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { cutoffId, 1 }, "Cutoff",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f), 20000.0f));

    for (auto i = 0; i < numLfos; ++i)
    {
        auto n = juce::String (i + 1);
        
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { lfoRateId (i), 2 }, "LFO Rate " + n,
            juce::NormalisableRange<float> (0.01f, 20.0f, 0.01f, 0.3f), 1.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { lfoDepthId (i), 2 }, "LFO Depth " + n,
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { lfoShapeId (i), 2 }, "LFO Shape " + n,
            waveShapeNames, 0));
    }

    for (auto i = 0; i < numModSources; ++i)
    {
        for (auto d = 0; d < numModDests; ++d)
        {
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { modId (i, d), 2 },
                modSourceNames[i] + " > " + modDestNames[d],
                juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
        }
    }

    return layout;
}

} // namespace juzi
