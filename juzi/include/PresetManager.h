#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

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
    static constexpr const char* xmlRootTag    = "JuziPreset";

    explicit PresetManager (juce::AudioProcessorValueTreeState& apvts);

    juce::File getPresetsDirectory() const;

    void refresh();
    const juce::StringArray& getPresetNames() const noexcept { return presetNames; }
    int  getCurrentIndex()        const noexcept { return currentIndex; }
    int  getNumInternalPresets()  const noexcept { return static_cast<int> (internalPresets.size()); }

    bool loadPreset (int index);
    void loadNext();
    void loadPrevious();

    bool savePreset (const juce::String& name);

    // Clears the "currently loaded" indicator without touching APVTS state.
    // Use when the state is replaced from outside (e.g. host session recall).
    void clearCurrentSelection();

private:
    struct InternalPreset
    {
        juce::String    name;
        juce::ValueTree state;
    };

    void registerInternalPresets();
    void refreshInternal();
    bool loadFromFile (const juce::File&);

    juce::AudioProcessorValueTreeState& apvts;
    std::vector<InternalPreset> internalPresets;
    juce::Array<juce::File>     userPresetFiles;
    juce::StringArray           presetNames;   // internal names, then user names
    int                         currentIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};

} // namespace juzi
