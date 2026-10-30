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
inline const juce::StringArray waveShapeNames{"Sine", "Saw", "Square", "Triangle"};

enum class FilterType
{
    Off = 0,
    LowPass,
    HighPass,
    BandPass
};
inline const juce::StringArray filterTypeNames{"Off", "Low Pass", "High Pass", "Band Pass"};

static constexpr size_t numOscs = 2;
static constexpr int numAdsrs = 2;
static constexpr int numLfos = 2;
inline constexpr float polyphonyHeadroomRampSeconds = 0.01f;
inline constexpr double pitchBendRangeSemitones = 2.0;
inline constexpr int modWheelController = 1;
inline const juce::StringArray modSourceNames{"ADSR1", "ADSR2", "LFO1", "LFO2", "ModWheel"};

enum class ModSourceType
{
    ADSR,
    LFO,
    ModWheel
};

struct ModSourceInfo
{
    ModSourceType type;
    int typeIndex; // index within its type (which ADSR or which LFO)
};

inline constexpr std::array modSources{ModSourceInfo{ModSourceType::ADSR, 0}, ModSourceInfo{ModSourceType::ADSR, 1},
                                       ModSourceInfo{ModSourceType::LFO, 0}, ModSourceInfo{ModSourceType::LFO, 1},
                                       ModSourceInfo{ModSourceType::ModWheel, 0}};

static constexpr auto numModSources = static_cast<int> (modSources.size ());

enum class ModDest
{
    Vca = 0,
    Filter,
    LastModDest
};
inline const juce::StringArray modDestNames{"VCA", "Filter"};
static constexpr auto numModDests = static_cast<int> (ModDest::LastModDest);

} // namespace juzi