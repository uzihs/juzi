#pragma once
#include <cstddef>
#include <juce_audio_processors/juce_audio_processors.h>

namespace juzi
{

enum class WaveShape
{
    Sine = 0,
    Saw,
    Square,
    Triangle
};
inline const juce::StringArray waveShapeNames { "Sine", "Saw", "Square", "Triangle" };

enum class FilterType
{
    Off = 0,
    LowPass,
    HighPass,
    BandPass
};
inline const juce::StringArray filterTypeNames { "Off", "Low Pass", "High Pass", "Band Pass" };

static constexpr int numAdsrs = 2;
static constexpr int numLfos = 1;
inline const juce::StringArray modSourceNames { "Adsr1", "Adsr2", "Lfo1" };

enum class ModSourceType { Adsr, Lfo };

struct ModSourceInfo
{
    ModSourceType type;
    int localIndex;   // index within its type (which ADSR or which LFO)
};

inline constexpr std::array modSources {
    ModSourceInfo { ModSourceType::Adsr, 0 },
    ModSourceInfo { ModSourceType::Adsr, 1 },
    ModSourceInfo { ModSourceType::Lfo,  0 }
};

static constexpr int numModSources = static_cast<int> (modSources.size());

enum class ModDest
{
    Vca = 0,
    Filter,
    LastModDest
};
inline const juce::StringArray modDestNames { "VCA", "Filter" };
static constexpr int numModDests = static_cast<int>(ModDest::LastModDest);

}