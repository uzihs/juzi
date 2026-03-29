#pragma once

#include <cstddef>
#include <juce_audio_processors/juce_audio_processors.h>
#include "juzi_consts.h"

namespace juzi
{

struct Parameters
{
    // ── Parameter IDs ───────────────────────────────────────
    static constexpr auto waveShapeId  = "waveShape";
    static constexpr auto filterTypeId = "filterType";
    static constexpr auto cutoffId     = "cutoff";

    static inline juce::String attackId (int i)  { return "attack" + juce::String (i + 1); }
    static inline juce::String decayId (int i)   { return "decay" + juce::String (i + 1); }
    static inline juce::String sustainId (int i) { return "sustain" + juce::String (i + 1); }
    static inline juce::String releaseId (int i) { return "release" + juce::String (i + 1); }

    static inline juce::String lfoRateId (int i)  { return "lfoRate" + juce::String (i + 1); }
    static inline juce::String lfoDepthId (int i) { return "lfoDepth" + juce::String (i + 1); }
    static inline juce::String lfoShapeId (int i) { return "lfoShape" + juce::String (i + 1); }

    static inline juce::String modId (int source, int dest)
    {
        return "mod" + modSourceNames[source] + "To" + modDestNames[dest];
    }

    // ── Construction & Layout ───────────────────────────────
    explicit Parameters (juce::AudioProcessorValueTreeState& state)
        : waveShape  (getParam<juce::AudioParameterChoice> (state, waveShapeId)),
          filterType (getParam<juce::AudioParameterChoice> (state, filterTypeId)),
          cutoff     (getParam<juce::AudioParameterFloat>  (state, cutoffId)),
          adsrs {{
              { getParam<juce::AudioParameterFloat> (state, attackId (0)),
                getParam<juce::AudioParameterFloat> (state, decayId (0)),
                getParam<juce::AudioParameterFloat> (state, sustainId (0)),
                getParam<juce::AudioParameterFloat> (state, releaseId (0)) },
              { getParam<juce::AudioParameterFloat> (state, attackId (1)),
                getParam<juce::AudioParameterFloat> (state, decayId (1)),
                getParam<juce::AudioParameterFloat> (state, sustainId (1)),
                getParam<juce::AudioParameterFloat> (state, releaseId (1)) }
          }},
          lfos {{
              { getParam<juce::AudioParameterFloat>  (state, lfoRateId (0)),
                getParam<juce::AudioParameterFloat>  (state, lfoDepthId (0)),
                getParam<juce::AudioParameterChoice> (state, lfoShapeId (0)) }
          }}
    {
        for (auto s = 0; s < numModSources; ++s)
            for (auto d = 0; d < numModDests; ++d)
                mod[static_cast<size_t>(s)][static_cast<size_t>(d)] = &getParam<juce::AudioParameterFloat> (state, modId (s, d));
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // ── Oscillator & Filter ─────────────────────────────────
    juce::AudioParameterChoice& waveShape;
    juce::AudioParameterChoice& filterType;
    juce::AudioParameterFloat&  cutoff;

    // ── ADSR Envelopes ──────────────────────────────────────
    struct Adsr
    {
        juce::AudioParameterFloat& attack;
        juce::AudioParameterFloat& decay;
        juce::AudioParameterFloat& sustain;
        juce::AudioParameterFloat& release;

        juce::ADSR::Parameters get() const
        {
            return { attack.get(), decay.get(), sustain.get(), release.get() };
        }
    };

    std::array<Adsr, numAdsrs> adsrs;

    // ── LFOs ────────────────────────────────────────────────
    struct Lfo
    {
        juce::AudioParameterFloat&  rate;
        juce::AudioParameterFloat&  depth;
        juce::AudioParameterChoice& shape;
    };

    std::array<Lfo, numLfos> lfos;

    // ── Mod Matrix [source][dest] ───────────────────────────
    std::array<std::array<juce::AudioParameterFloat*, numModDests>, numModSources> mod {};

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
