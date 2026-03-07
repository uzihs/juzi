#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SynthVoice.h"

namespace juzi
{

struct Parameters
{
    // Parameter IDs
    static constexpr auto waveShapeId = "waveShape";
    static constexpr auto attackId    = "attack";
    static constexpr auto decayId     = "decay";
    static constexpr auto sustainId   = "sustain";
    static constexpr auto releaseId   = "release";

    explicit Parameters (juce::AudioProcessorValueTreeState& state)
        : waveShape (state.getRawParameterValue (waveShapeId)),
          attack    (state.getRawParameterValue (attackId)),
          decay     (state.getRawParameterValue (decayId)),
          sustain   (state.getRawParameterValue (sustainId)),
          release   (state.getRawParameterValue (releaseId))
    {
        jassert (waveShape != nullptr);
        jassert (attack    != nullptr);
        jassert (decay     != nullptr);
        jassert (sustain   != nullptr);
        jassert (release   != nullptr);
    }

    juce::ADSR::Parameters getAdsrParameters() const
    {
        return { attack->load(), decay->load(), sustain->load(), release->load() };
    }

    int getWaveShape() const
    {
        return static_cast<int> (waveShape->load());
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { waveShapeId, 1 }, "Wave Shape",
            waveShapeNames, 0));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { attackId, 1 }, "Attack",
            juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.1f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { decayId, 1 }, "Decay",
            juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.1f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { sustainId, 1 }, "Sustain",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { releaseId, 1 }, "Release",
            juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.3f));

        return layout;
    }

private:
    std::atomic<float>* waveShape = nullptr;
    std::atomic<float>* attack    = nullptr;
    std::atomic<float>* decay     = nullptr;
    std::atomic<float>* sustain   = nullptr;
    std::atomic<float>* release   = nullptr;

    JUCE_DECLARE_NON_COPYABLE (Parameters)
    JUCE_DECLARE_NON_MOVEABLE (Parameters)
};

} // namespace juzi
