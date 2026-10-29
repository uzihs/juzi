#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace juzi
{

template <typename DeviceManager>
void connectPlayMidiInputs (DeviceManager& manager, const juce::Array<juce::MidiDeviceInfo>& devices,
                            juce::StringArray& previousIdentifiers)
{
    juce::StringArray currentIdentifiers;
    for (const auto& device : devices)
        if (device.name == "play_midi" || device.name.startsWith ("play_midi:"))
            currentIdentifiers.add (device.identifier);

    for (const auto& identifier : previousIdentifiers)
        if (!currentIdentifiers.contains (identifier))
            manager.setMidiInputDeviceEnabled (identifier, false);

    for (const auto& device : devices)
    {
        if (device.name != "play_midi" && !device.name.startsWith ("play_midi:"))
            continue;
        if (manager.isMidiInputDeviceEnabled (device.identifier))
            continue;

        manager.setMidiInputDeviceEnabled (device.identifier, true);
        if (!manager.isMidiInputDeviceEnabled (device.identifier))
            juce::Logger::writeToLog ("Could not enable MIDI input '" + device.name + "' (" + device.identifier +
                                      "); retrying in one second.");
    }
    previousIdentifiers = std::move (currentIdentifiers);
}

class PlayMidiConnection final : private juce::Timer
{
public:
    explicit PlayMidiConnection (juce::AudioDeviceManager& manager) : deviceManager (manager) { startTimer (1000); }

    ~PlayMidiConnection () override { stopTimer (); }

private:
    void timerCallback () override
    {
        connectPlayMidiInputs (deviceManager, juce::MidiInput::getAvailableDevices (), previousIdentifiers);
    }

    juce::AudioDeviceManager& deviceManager;
    juce::StringArray previousIdentifiers;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlayMidiConnection)
};

} // namespace juzi
