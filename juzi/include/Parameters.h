#pragma once

#include <cstddef>
#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterHolder.h"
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

    // Root type of the serialised parameter state (unchanged from the former APVTS state for compatibility).
    static constexpr auto stateType = "Parameters";

    // ── Construction & State ────────────────────────────────
    // Creates every parameter and hands ownership to the processor, in the order the host sees them.
    explicit Parameters (juce::AudioProcessor& processor);

    // Snapshot of all parameter values, safe to call from any thread. Never call it from processBlock: it
    // waits for a concurrent replaceState() to finish so the snapshot never mixes old and new values.
    juce::ValueTree copyState () const;

    // Applies a snapshot created by copyState() (or an older version of it). Parameters missing from the
    // snapshot are reset to their defaults. Returns false, leaving the parameters untouched, if the
    // snapshot has the wrong type. Safe to call from any thread except the audio thread; concurrent calls
    // to copyState() and replaceState() are applied one at a time.
    bool replaceState (const juce::ValueTree& state);

    // Parameter members are declared in host parameter order because their initialisers create them.

    // ── Oscillators ─────────────────────────────────────────
    struct OscParams
    {
        juce::AudioParameterChoice* shape = nullptr;
        juce::AudioParameterFloat* level = nullptr;
    };
    std::array<OscParams, numOscs> oscs;

    // ── Noise & Output ──────────────────────────────────────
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

    // ── Filter ──────────────────────────────────────────────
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
    std::array<std::array<juce::AudioParameterFloat*, numModDests>, numModSources> mod;

    JUCE_DECLARE_NON_COPYABLE (Parameters)
    JUCE_DECLARE_NON_MOVEABLE (Parameters)

private:
    using Builder = JuceParameterHolder::Builder;

    Parameters (juce::AudioProcessor& processor, Builder builder);

    static std::array<OscParams, numOscs> addOscs (Builder&);
    static std::array<Adsr, numAdsrs> addAdsrs (Builder&);
    static std::array<Lfo, numLfos> addLfos (Builder&);
    static std::array<std::array<juce::AudioParameterFloat*, numModDests>, numModSources> addModMatrix (Builder&);

    JuceParameterHolder holder;

    // Serialises whole-state snapshots and replacements. Recursive, so a parameter listener that saves the
    // state while replaceState() notifies it cannot deadlock. The audio thread never takes it.
    mutable juce::CriticalSection stateLock;
};

} // namespace juzi
