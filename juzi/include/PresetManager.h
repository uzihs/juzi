#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include <wolfsound/juce/wolfsound_ParameterHolder.hpp>
#include <variant>

namespace juzi
{

// Preset store with built-in factory presets and disk-backed user presets.
//
// Internal (factory) presets are registered in code at construction and always
// appear first. User presets are loaded from "*.juzipreset" XML files in the
// user data directory and follow the internal ones. The combined list is
// exposed via getPresetNames(); getNumInternalPresets() marks the boundary so
// the UI can render a separator. Save only writes user presets — internal
// presets are read-only.
//
// All public methods must be called from the message thread.
class PresetManager : public juce::ChangeBroadcaster
{
public:
    static constexpr const char* fileExtension = ".juzipreset";
    static constexpr const char* xmlRootTag = "JuziPreset";

    explicit PresetManager (wolfsound::JuceParameterHolder& parameters);

    juce::File getPresetsDirectory () const;

    // Points user presets at another folder and rescans it. The default is the
    // per-user application data folder; tests use this to stay hermetic.
    void setPresetsDirectory (const juce::File& directory);

    juce::StringArray getPresetNames () const;
    int getCurrentIndex () const noexcept { return currentIndex; }
    int getNumInternalPresets () const noexcept;

    bool loadPreset (int index);
    void loadNext ();
    void loadPrevious ();

    bool savePreset (const juce::String& name);

    // Clears the "currently loaded" indicator without touching parameter values.
    // Use when the state is replaced from outside (e.g. host session recall).
    void clearCurrentSelection ();

private:
    struct PresetEntry
    {
        juce::String name;
        std::variant<juce::ValueTree, juce::File> source;

        bool isInternal () const noexcept { return std::holds_alternative<juce::ValueTree> (source); }
        const juce::ValueTree& getInternalState () const noexcept { return std::get<juce::ValueTree> (source); }
        const juce::File& getUserFile () const noexcept { return std::get<juce::File> (source); }
    };

    void registerInternalPresets ();
    void refreshPresetsList ();
    bool loadFromFile (const juce::File&);
    int getNumPresets () const noexcept { return static_cast<int> (presets.size ()); }

    wolfsound::JuceParameterHolder& parameters;
    juce::File presetsDirectory;
    std::vector<PresetEntry> presets; // internal presets first, then user presets
    int currentIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};

} // namespace juzi
