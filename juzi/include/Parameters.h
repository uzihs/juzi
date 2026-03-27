#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SynthVoice.h"

namespace juzi
{

struct Parameters
{
    // Singleton parameter IDs
    static constexpr auto waveShapeId  = "waveShape";
    static constexpr auto filterTypeId = "filterType";
    static constexpr auto cutoffId     = "cutoff";

    // Indexed ADSR parameter ID helpers
    static inline juce::String attackId (int i)  { return "attack" + juce::String (i + 1); }
    static inline juce::String decayId (int i)   { return "decay" + juce::String (i + 1); }
    static inline juce::String sustainId (int i) { return "sustain" + juce::String (i + 1); }
    static inline juce::String releaseId (int i) { return "release" + juce::String (i + 1); }

    // Indexed mod matrix parameter ID helper: modAdsr{source+1}To{destName}
    static inline juce::String modId (int source, int dest)
    {
        return "modAdsr" + juce::String (source + 1) + "To" + modDestNames[dest];
    }

    // LFO parameter ID helpers
    static inline juce::String lfoRateId (int i)  { return "lfoRate" + juce::String (i + 1); }
    static inline juce::String lfoDepthId (int i) { return "lfoDepth" + juce::String (i + 1); }
    static inline juce::String lfoShapeId (int i) { return "lfoShape" + juce::String (i + 1); }

    static inline juce::String lfoModId (int source, int dest)
    {
        return "modLfo" + juce::String (source + 1) + "To" + modDestNames[dest];
    }

    // Unified mod source helpers (ADSRs first, then LFOs)
    static inline juce::String modSourceId (int source, int dest)
    {
        if (source < static_cast<int> (numAdsrs))
            return modId (source, dest);
        return lfoModId (source - static_cast<int> (numAdsrs), dest);
    }

    static inline juce::String modSourceName (int source)
    {
        if (source < static_cast<int> (numAdsrs))
            return "ADSR " + juce::String (source + 1);
        return "LFO " + juce::String (source - static_cast<int> (numAdsrs) + 1);
    }

    explicit Parameters (juce::AudioProcessorValueTreeState& state)
        : waveShape  (state.getRawParameterValue (waveShapeId)),
          filterType (state.getRawParameterValue (filterTypeId)),
          cutoff     (state.getRawParameterValue (cutoffId))
    {
        jassert (waveShape  != nullptr);
        jassert (filterType != nullptr);
        jassert (cutoff     != nullptr);

        for (size_t i = 0; i < numAdsrs; ++i)
        {
            attack[i]  = state.getRawParameterValue (attackId (static_cast<int> (i)));
            decay[i]   = state.getRawParameterValue (decayId (static_cast<int> (i)));
            sustain[i] = state.getRawParameterValue (sustainId (static_cast<int> (i)));
            release[i] = state.getRawParameterValue (releaseId (static_cast<int> (i)));

            jassert (attack[i]  != nullptr);
            jassert (decay[i]   != nullptr);
            jassert (sustain[i] != nullptr);
            jassert (release[i] != nullptr);

            for (size_t d = 0; d < numModDests; ++d)
            {
                modAmount[i][d] = state.getRawParameterValue (modId (static_cast<int> (i), static_cast<int> (d)));
                jassert (modAmount[i][d] != nullptr);
            }
        }

        for (size_t i = 0; i < numLfos; ++i)
        {
            lfoRate[i]  = state.getRawParameterValue (lfoRateId (static_cast<int> (i)));
            lfoDepth[i] = state.getRawParameterValue (lfoDepthId (static_cast<int> (i)));
            lfoShape[i] = state.getRawParameterValue (lfoShapeId (static_cast<int> (i)));

            jassert (lfoRate[i]  != nullptr);
            jassert (lfoDepth[i] != nullptr);
            jassert (lfoShape[i] != nullptr);

            for (size_t d = 0; d < numModDests; ++d)
            {
                lfoModAmount[i][d] = state.getRawParameterValue (lfoModId (static_cast<int> (i), static_cast<int> (d)));
                jassert (lfoModAmount[i][d] != nullptr);
            }
        }
    }

    juce::ADSR::Parameters getAdsrParameters (size_t index) const
    {
        return { attack[index]->load(), decay[index]->load(),
                 sustain[index]->load(), release[index]->load() };
    }

    int getWaveShape() const
    {
        return static_cast<int> (waveShape->load());
    }

    int getFilterType() const
    {
        return static_cast<int> (filterType->load());
    }

    float getCutoff() const
    {
        return cutoff->load();
    }

    float getModAmount (size_t source, size_t dest) const { return modAmount[source][dest]->load(); }

    float getLfoRate (size_t index) const { return lfoRate[index]->load(); }
    float getLfoDepth (size_t index) const { return lfoDepth[index]->load(); }
    int getLfoShape (size_t index) const { return static_cast<int> (lfoShape[index]->load()); }
    float getLfoModAmount (size_t source, size_t dest) const { return lfoModAmount[source][dest]->load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { waveShapeId, 1 }, "Wave Shape",
            waveShapeNames, 0));

        for (size_t i = 0; i < numAdsrs; ++i)
        {
            auto n = juce::String (i + 1);

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { attackId (static_cast<int> (i)), 2 }, "Attack " + n,
                juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.1f));

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { decayId (static_cast<int> (i)), 2 }, "Decay " + n,
                juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.1f));

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { sustainId (static_cast<int> (i)), 2 }, "Sustain " + n,
                juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { releaseId (static_cast<int> (i)), 2 }, "Release " + n,
                juce::NormalisableRange<float> (0.01f, 5.0f, 0.01f, 0.3f), 0.3f));
        }

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { filterTypeId, 1 }, "Filter Type",
            filterTypeNames, 0));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { cutoffId, 1 }, "Cutoff",
            juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f), 20000.0f));

        // Mod matrix amounts
        for (size_t i = 0; i < numAdsrs; ++i)
        {
            auto n = juce::String (i + 1);

            for (size_t d = 0; d < numModDests; ++d)
            {
                auto defaultVal = (i == 0 && d == static_cast<size_t> (ModDest::Vca)) ? 1.0f : 0.0f;

                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    juce::ParameterID { modId (static_cast<int> (i), static_cast<int> (d)), 2 },
                    "ADSR" + n + " > " + modDestNames[static_cast<int> (d)],
                    juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), defaultVal));
            }
        }

        // LFO parameters
        for (size_t i = 0; i < numLfos; ++i)
        {
            auto n = juce::String (i + 1);

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { lfoRateId (static_cast<int> (i)), 2 }, "LFO Rate " + n,
                juce::NormalisableRange<float> (0.01f, 20.0f, 0.01f, 0.3f), 1.0f));

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { lfoDepthId (static_cast<int> (i)), 2 }, "LFO Depth " + n,
                juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { lfoShapeId (static_cast<int> (i)), 2 }, "LFO Shape " + n,
                waveShapeNames, 0));

            for (size_t d = 0; d < numModDests; ++d)
            {
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    juce::ParameterID { lfoModId (static_cast<int> (i), static_cast<int> (d)), 2 },
                    "LFO" + n + " > " + modDestNames[static_cast<int> (d)],
                    juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
            }
        }

        return layout;
    }

private:
    std::atomic<float>* waveShape  = nullptr;
    std::atomic<float>* filterType = nullptr;
    std::atomic<float>* cutoff     = nullptr;

    std::array<std::atomic<float>*, numAdsrs> attack {};
    std::array<std::atomic<float>*, numAdsrs> decay {};
    std::array<std::atomic<float>*, numAdsrs> sustain {};
    std::array<std::atomic<float>*, numAdsrs> release {};
    std::array<std::array<std::atomic<float>*, numModDests>, numAdsrs> modAmount {};

    std::array<std::atomic<float>*, numLfos> lfoRate {};
    std::array<std::atomic<float>*, numLfos> lfoDepth {};
    std::array<std::atomic<float>*, numLfos> lfoShape {};
    std::array<std::array<std::atomic<float>*, numModDests>, numLfos> lfoModAmount {};

    JUCE_DECLARE_NON_COPYABLE (Parameters)
    JUCE_DECLARE_NON_MOVEABLE (Parameters)
};

} // namespace juzi
