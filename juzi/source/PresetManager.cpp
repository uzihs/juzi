#include "../include/PresetManager.h"

#include <PresetData.h>
#include <algorithm>

namespace juzi
{

namespace
{
    // Init must always appear first; everything else is alphabetical.
    constexpr const char* initPresetName = "Init";

    bool internalPresetLess (const juce::String& a, const juce::String& b)
    {
        if (a == initPresetName) return b != initPresetName;
        if (b == initPresetName) return false;
        return a.compareIgnoreCase (b) < 0;
    }

    juce::File getDefaultPresetsDirectory()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Juzi")
            .getChildFile ("Presets");
    }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s)
    : apvts (s),
      presetsDirectory (getDefaultPresetsDirectory())
{
    registerInternalPresets();
    refreshPresetsList();

    // Default to the first internal preset on launch (typically "Init").
    if (! presets.empty() && presets.front().isInternal())
    {
        apvts.replaceState (presets.front().getInternalState().createCopy());
        currentIndex = 0;
    }
}

juce::StringArray PresetManager::getPresetNames() const
{
    juce::StringArray names;
    names.ensureStorageAllocated (getNumPresets());

    for (const auto& preset : presets)
        names.add (preset.name);

    return names;
}

int PresetManager::getNumInternalPresets() const noexcept
{
    int count = 0;
    for (const auto& preset : presets)
    {
        if (! preset.isInternal())
            break;
        ++count;
    }

    return count;
}

void PresetManager::clearCurrentSelection()
{
    if (currentIndex == -1)
        return;
    currentIndex = -1;
    sendChangeMessage();
}

void PresetManager::registerInternalPresets()
{
    presets.clear();

    const juce::String extension (fileExtension);

    for (int i = 0; i < PresetData::namedResourceListSize; ++i)
    {
        juce::String originalName (PresetData::originalFilenames[i]);
        if (! originalName.endsWithIgnoreCase (extension))
            continue;

        int dataSize = 0;
        auto* data = PresetData::getNamedResource (PresetData::namedResourceList[i], dataSize);
        if (data == nullptr || dataSize <= 0)
            continue;

        auto xml = juce::parseXML (juce::String::fromUTF8 (data, dataSize));
        if (xml == nullptr || ! xml->hasTagName (xmlRootTag))
        {
            jassertfalse; // malformed factory preset
            continue;
        }

        auto* inner = xml->getFirstChildElement();
        if (inner == nullptr || ! inner->hasTagName (apvts.state.getType()))
        {
            jassertfalse;
            continue;
        }

        auto presetName = originalName.upToLastOccurrenceOf (extension, false, true);
        presets.push_back ({ presetName, juce::ValueTree::fromXml (*inner) });
    }

    std::ranges::sort (presets, internalPresetLess, &PresetEntry::name);
}

juce::File PresetManager::getPresetsDirectory() const
{
    if (! presetsDirectory.isDirectory())
        presetsDirectory.createDirectory();

    return presetsDirectory;
}

void PresetManager::setPresetsDirectory (const juce::File& directory)
{
    presetsDirectory = directory;
    refreshPresetsList();
    sendChangeMessage();
}

void PresetManager::refreshPresetsList()
{
    const auto numInternal = getNumInternalPresets();
    const auto numPresets = getNumPresets();

    // Keep the right selection after the refresh: if the previously selected preset is still present, select it; otherwise, clear selection. 
    //  User presets are matched by file reference first (handles renaming), then by name (handles duplicates and missing files). 
    //  Internal presets are matched by name.
    auto previousName = (currentIndex >= 0 && juce::isPositiveAndBelow (currentIndex, numPresets))
                          ? presets[static_cast<size_t> (currentIndex)].name
                          : juce::String();
    bool previousWasInternal = currentIndex >= 0
                                 && juce::isPositiveAndBelow (currentIndex, numPresets)
                                 && presets[static_cast<size_t> (currentIndex)].isInternal();
    auto previousUserFile = (! previousWasInternal
                              && currentIndex >= 0
                              && juce::isPositiveAndBelow (currentIndex, numPresets))
                              ? presets[static_cast<size_t> (currentIndex)].getUserFile()
                              : juce::File();

    std::erase_if (presets,
                   [] (const PresetEntry& p)
                   {
                       return ! p.isInternal();
                   });

    juce::Array<juce::File> foundFiles;
    getPresetsDirectory().findChildFiles (foundFiles, juce::File::findFiles, false,
                                          juce::String ("*") + fileExtension);

    std::ranges::sort (foundFiles,
                       [] (const juce::File& a, const juce::File& b)
                       {
                           return a.getFileNameWithoutExtension()
                                      .compareIgnoreCase (b.getFileNameWithoutExtension()) < 0;
                       });

    for (auto& f : foundFiles)
        presets.push_back ({ f.getFileNameWithoutExtension(), f });

    // Restore selection if possible, otherwise default to no selection.
    if (previousName.isEmpty())
    {
        currentIndex = -1;
    }
    else if (previousWasInternal)
    {
        currentIndex = -1;
        for (int i = 0; i < numInternal; ++i)
        {
            if (presets[static_cast<size_t> (i)].name == previousName)
            {
                currentIndex = i;
                break;
            }
        }
    }
    else
    {
        currentIndex = -1;
        for (int i = numInternal; i < getNumPresets(); ++i)
        {
            const auto& preset = presets[static_cast<size_t> (i)];
            if (preset.isInternal())
                continue;

            if (preset.getUserFile() == previousUserFile)
            {
                currentIndex = i;
                break;
            }
        }

        if (currentIndex == -1)
        {
            for (int i = numInternal; i < getNumPresets(); ++i)
            {
                if (presets[static_cast<size_t> (i)].name == previousName)
                {
                    currentIndex = i;
                    break;
                }
            }
        }
    }
}

bool PresetManager::loadFromFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (xmlRootTag))
        return false;

    auto* inner = xml->getFirstChildElement();
    if (inner == nullptr || ! inner->hasTagName (apvts.state.getType()))
        return false;

    apvts.replaceState (juce::ValueTree::fromXml (*inner));
    return true;
}

bool PresetManager::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPresets()))
        return false;

    const auto& preset = presets[static_cast<size_t> (index)];
    if (preset.isInternal())
    {
        apvts.replaceState (preset.getInternalState().createCopy());
    }
    else
    {
        if (! loadFromFile (preset.getUserFile()))
            return false;
    }

    currentIndex = index;
    sendChangeMessage();
    return true;
}

void PresetManager::loadNext()
{
    auto next = currentIndex + 1;
    if (next < getNumPresets())
        loadPreset (next);
}

void PresetManager::loadPrevious()
{
    auto prev = currentIndex - 1;
    if (prev >= 0)
        loadPreset (prev);
}

bool PresetManager::savePreset (const juce::String& rawName)
{
    auto name = rawName.trim();
    if (name.isEmpty())
        return false;

    auto safeName = juce::File::createLegalFileName (name);
    auto file = getPresetsDirectory().getChildFile (safeName + fileExtension);

    juce::XmlElement root (xmlRootTag);
    auto inner = apvts.copyState().createXml();
    if (inner)
        root.addChildElement (inner.release());

    if (! file.replaceWithText (root.toString()))
        return false;

    refreshPresetsList();

    // Resolve by file (avoids name collisions with internal presets).
    currentIndex = -1;
    const auto numInternal = getNumInternalPresets();
    for (int i = numInternal; i < getNumPresets(); ++i)
    {
        const auto& preset = presets[static_cast<size_t> (i)];
        if (! preset.isInternal() && preset.getUserFile() == file)
        {
            currentIndex = i;
            break;
        }
    }

    sendChangeMessage();
    return true;
}

} // namespace juzi
