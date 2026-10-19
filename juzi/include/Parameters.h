#pragma once

#include <cstddef>
#include <juce_audio_processors/juce_audio_processors.h>
#include <wolfsound/juce/wolfsound_ParameterHolder.hpp>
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
    static constexpr auto stateType = "Parameters";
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

    // ── Construction & State ────────────────────────────────
    explicit Parameters (wolfsound::JuceParameterHolder::Builder& builder);
    static juce::RangedAudioParameter& getParameter (juce::AudioProcessor& processor, juce::StringRef parameterId);
    static juce::ValueTree createState (wolfsound::JuceParameterHolder& parameters);
    static void applyState (wolfsound::JuceParameterHolder& parameters, const juce::ValueTree& state);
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
    juce::AudioParameterChoice& filterType;
    juce::AudioParameterFloat& cutoff;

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
};

} // namespace juzi
