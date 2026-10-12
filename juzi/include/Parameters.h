#pragma once

#include <cstddef>
#include <juce_audio_processors/juce_audio_processors.h>
#include "juzi_consts.h"

namespace juzi
{

struct Parameters
{
    // ── Parameter IDs ───────────────────────────────────────
    static constexpr auto filterTypeId = "filterType";
    static constexpr auto cutoffId = "cutoff";
    static constexpr auto noiseLevelId = "noiseLevel";
    static constexpr auto outputVolumeId = "outputVolume";
    static constexpr auto outputVolumeStateVersionProperty = "outputVolumeStateVersion";
    static constexpr int outputVolumeStateVersion = 1;
    static constexpr float outputVolumeMinimumDb = -60.0f;

    static inline juce::String oscShapeId (int i) { return "oscShape" + juce::String (i + 1); }
    static inline juce::String oscLevelId (int i) { return "oscLevel" + juce::String (i + 1); }

    static inline juce::String attackId (int i) { return "attack" + juce::String (i + 1); }
    static inline juce::String decayId (int i) { return "decay" + juce::String (i + 1); }
    static inline juce::String sustainId (int i) { return "sustain" + juce::String (i + 1); }
    static inline juce::String releaseId (int i) { return "release" + juce::String (i + 1); }

    static inline juce::String lfoRateId (int i) { return "lfoRate" + juce::String (i + 1); }
    static inline juce::String lfoDepthId (int i) { return "lfoDepth" + juce::String (i + 1); }
    static inline juce::String lfoShapeId (int i) { return "lfoShape" + juce::String (i + 1); }

    static inline juce::String modId (int source, int dest)
    {
        return "mod" + modSourceNames[source] + "To" + modDestNames[dest];
    }

    // ── Construction & Layout ───────────────────────────────
    explicit Parameters (juce::AudioProcessorValueTreeState& state)
        : filterType (getParam<juce::AudioParameterChoice> (state, filterTypeId)),
          cutoff (getParam<juce::AudioParameterFloat> (state, cutoffId)),
          noiseLevel (getParam<juce::AudioParameterFloat> (state, noiseLevelId)),
          outputVolume (getParam<juce::AudioParameterFloat> (state, outputVolumeId))
    {
        for (int i = 0; i < static_cast<int> (numOscs); ++i)
            oscs[static_cast<size_t> (i)] = {&getParam<juce::AudioParameterChoice> (state, oscShapeId (i)),
                                             &getParam<juce::AudioParameterFloat> (state, oscLevelId (i))};

        for (int i = 0; i < numAdsrs; ++i)
            adsrs[static_cast<size_t> (i)] = {&getParam<juce::AudioParameterFloat> (state, attackId (i)),
                                              &getParam<juce::AudioParameterFloat> (state, decayId (i)),
                                              &getParam<juce::AudioParameterFloat> (state, sustainId (i)),
                                              &getParam<juce::AudioParameterFloat> (state, releaseId (i))};

        for (int i = 0; i < numLfos; ++i)
            lfos[static_cast<size_t> (i)] = {&getParam<juce::AudioParameterFloat> (state, lfoRateId (i)),
                                             &getParam<juce::AudioParameterFloat> (state, lfoDepthId (i)),
                                             &getParam<juce::AudioParameterChoice> (state, lfoShapeId (i))};

        for (auto s = 0; s < numModSources; ++s)
            for (auto d = 0; d < numModDests; ++d)
                mod[static_cast<size_t> (s)][static_cast<size_t> (d)] =
                    &getParam<juce::AudioParameterFloat> (state, modId (s, d));
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout ();
    static void markOutputVolumeStateCurrent (juce::ValueTree& state);
    static void migrateLegacyOutputVolumeState (juce::ValueTree& state);

    // ── Oscillators ─────────────────────────────────────────
    struct OscParams
    {
        juce::AudioParameterChoice* shape = nullptr;
        juce::AudioParameterFloat* level = nullptr;
    };
    std::array<OscParams, numOscs> oscs;

    // ── Filter & Noise ──────────────────────────────────────
    juce::AudioParameterChoice& filterType;
    juce::AudioParameterFloat& cutoff;
    juce::AudioParameterFloat& noiseLevel;
    juce::AudioParameterFloat& outputVolume;

    // ── ADSR Envelopes ──────────────────────────────────────
    struct Adsr
    {
        juce::AudioParameterFloat* attack = nullptr;
        juce::AudioParameterFloat* decay = nullptr;
        juce::AudioParameterFloat* sustain = nullptr;
        juce::AudioParameterFloat* release = nullptr;

        juce::ADSR::Parameters get () const
        {
            return {attack->get (), decay->get (), sustain->get (), release->get ()};
        }
    };

    std::array<Adsr, numAdsrs> adsrs;

    // ── LFOs ────────────────────────────────────────────────
    struct Lfo
    {
        juce::AudioParameterFloat* rate = nullptr;
        juce::AudioParameterFloat* depth = nullptr;
        juce::AudioParameterChoice* shape = nullptr;
    };

    std::array<Lfo, numLfos> lfos;

    // ── Mod Matrix [source][dest] ───────────────────────────
    std::array<std::array<juce::AudioParameterFloat*, numModDests>, numModSources> mod{};

    JUCE_DECLARE_NON_COPYABLE (Parameters)
    JUCE_DECLARE_NON_MOVEABLE (Parameters)

private:
    template <typename ParamType>
    static ParamType& getParam (juce::AudioProcessorValueTreeState& state, juce::StringRef paramId)
    {
        auto* p = dynamic_cast<ParamType*> (state.getParameter (paramId));
        jassert (p != nullptr);
        return *p;
    }
};

} // namespace juzi
