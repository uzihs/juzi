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
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s)
    : apvts (s)
{
    registerInternalPresets();
    refreshInternal();

    // Default to the first internal preset on launch (typically "Init").
    if (! internalPresets.empty())
    {
        apvts.replaceState (internalPresets.front().state.createCopy());
        currentIndex = 0;
    }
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
        internalPresets.push_back ({ presetName, juce::ValueTree::fromXml (*inner) });
    }

    std::sort (internalPresets.begin(), internalPresets.end(),
               [] (const InternalPreset& a, const InternalPreset& b)
               {
                   return internalPresetLess (a.name, b.name);
               });
}

juce::File PresetManager::getPresetsDirectory() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Juzi")
                   .getChildFile ("Presets");

    if (! dir.isDirectory())
        dir.createDirectory();

    return dir;
}

void PresetManager::refreshInternal()
{
    const auto numInternal = static_cast<int> (internalPresets.size());

    auto previousName = (currentIndex >= 0 && currentIndex < presetNames.size())
                          ? presetNames[currentIndex]
                          : juce::String();
    bool previousWasInternal = currentIndex >= 0 && currentIndex < numInternal;

    userPresetFiles.clearQuick();
    presetNames.clearQuick();

    for (auto& ip : internalPresets)
        presetNames.add (ip.name);

    juce::Array<juce::File> found;
    getPresetsDirectory().findChildFiles (found, juce::File::findFiles, false,
                                          juce::String ("*") + fileExtension);

    std::sort (found.begin(), found.end(),
               [] (const juce::File& a, const juce::File& b)
               {
                   return a.getFileNameWithoutExtension()
                              .compareIgnoreCase (b.getFileNameWithoutExtension()) < 0;
               });

    for (auto& f : found)
    {
        userPresetFiles.add (f);
        presetNames.add (f.getFileNameWithoutExtension());
    }

    if (previousName.isEmpty())
    {
        currentIndex = -1;
    }
    else if (previousWasInternal)
    {
        currentIndex = presetNames.indexOf (previousName);
    }
    else
    {
        currentIndex = -1;
        for (int i = numInternal; i < presetNames.size(); ++i)
        {
            if (presetNames[i] == previousName)
            {
                currentIndex = i;
                break;
            }
        }
    }
}

void PresetManager::refresh()
{
    refreshInternal();
    sendChangeMessage();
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
    if (! juce::isPositiveAndBelow (index, presetNames.size()))
        return false;

    const auto numInternal = static_cast<int> (internalPresets.size());
    if (index < numInternal)
    {
        apvts.replaceState (internalPresets[static_cast<size_t> (index)].state.createCopy());
    }
    else
    {
        if (! loadFromFile (userPresetFiles.getReference (index - numInternal)))
            return false;
    }

    currentIndex = index;
    sendChangeMessage();
    return true;
}

void PresetManager::loadNext()
{
    auto next = currentIndex + 1;
    if (next < presetNames.size())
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
    if (auto inner = apvts.copyState().createXml())
        root.addChildElement (inner.release());

    if (! file.replaceWithText (root.toString()))
        return false;

    refreshInternal();

    // Resolve by file (avoids name collisions with internal presets).
    auto userIdx = userPresetFiles.indexOf (file);
    currentIndex = userIdx >= 0
                     ? static_cast<int> (internalPresets.size()) + userIdx
                     : -1;

    sendChangeMessage();
    return true;
}

} // namespace juzi
