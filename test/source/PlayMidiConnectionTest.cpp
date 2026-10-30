#include <gtest/gtest.h>
#include <juzi/include/PlayMidiConnection.h>
#include <juzi/juzi.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include "helpers/UiDriver.h"
#include <set>

#if JUCE_MAC
#include <CoreMIDI/CoreMIDI.h>
#endif

namespace
{
struct MidiDevices
{
    juce::StringArray previousIdentifiers;
    std::set<juce::String> enabled;
    std::vector<juce::String> opened;
    bool failOpens = false;

    bool isMidiInputDeviceEnabled (const juce::String& id) const { return enabled.contains (id); }
    void setMidiInputDeviceEnabled (const juce::String& id, bool enable)
    {
        if (enable)
        {
            opened.push_back (id);
            if (!failOpens)
                enabled.insert (id);
        }
        else
        {
            enabled.erase (id);
        }
    }
};

void checkPorts (MidiDevices& manager, const juce::Array<juce::MidiDeviceInfo>& devices)
{
    juzi::connectPlayMidiInputs (manager, devices, manager.previousIdentifiers);
}

struct CapturedLog final : juce::Logger
{
    CapturedLog () { juce::Logger::setCurrentLogger (this); }
    ~CapturedLog () override { juce::Logger::setCurrentLogger (previous); }
    void logMessage (const juce::String& message) override { messages.add (message); }
    juce::Logger* previous = juce::Logger::getCurrentLogger ();
    juce::StringArray messages;
};
} // namespace

TEST (PlayMidiConnection, ConnectsOnlyTheToolWithoutDisturbingOtherInputs)
{
    MidiDevices manager;
    manager.enabled.insert ("keyboard");
    checkPorts (manager, {juce::MidiDeviceInfo{"Keyboard", "keyboard"}, juce::MidiDeviceInfo{"play_midi", "tool"},
                          juce::MidiDeviceInfo{"play_midi:play_midi", "linux-tool"},
                          juce::MidiDeviceInfo{"not_play_midi", "unrelated"}});
    EXPECT_EQ (manager.enabled, (std::set<juce::String>{"keyboard", "tool", "linux-tool"}));
    EXPECT_EQ (manager.opened, (std::vector<juce::String>{"tool", "linux-tool"}));
}

TEST (PlayMidiConnection, RepeatedChecksDoNotReopenAnEnabledInput)
{
    MidiDevices manager;
    const juce::Array<juce::MidiDeviceInfo> devices{juce::MidiDeviceInfo{"play_midi", "tool"}};
    checkPorts (manager, devices);
    checkPorts (manager, devices);
    EXPECT_EQ (manager.opened.size (), 1u);
}

TEST (PlayMidiConnection, FindsLatePortsAndReconnectsAfterARestartOrDisable)
{
    MidiDevices manager;
    checkPorts (manager, {});
    EXPECT_TRUE (manager.enabled.empty ());
    checkPorts (manager, {juce::MidiDeviceInfo{"play_midi", "old-id"}});
    EXPECT_TRUE (manager.enabled.contains ("old-id"));
    manager.enabled.clear ();
    checkPorts (manager, {});
    checkPorts (manager, {juce::MidiDeviceInfo{"play_midi", "new-id"}});
    EXPECT_TRUE (manager.enabled.contains ("new-id"));
    manager.enabled.clear ();
    checkPorts (manager, {juce::MidiDeviceInfo{"play_midi", "new-id"}});
    EXPECT_EQ (manager.opened, (std::vector<juce::String>{"old-id", "new-id", "new-id"}));
}

TEST (PlayMidiConnection, ReportsFailedOpensAndRetriesUntilSuccessful)
{
    CapturedLog log;
    MidiDevices manager;
    manager.failOpens = true;
    const juce::Array<juce::MidiDeviceInfo> devices{juce::MidiDeviceInfo{"play_midi", "tool"}};
    checkPorts (manager, devices);
    checkPorts (manager, devices);
    EXPECT_EQ (manager.opened.size (), 2u);
    EXPECT_EQ (log.messages.size (), 2);
    EXPECT_TRUE (log.messages[0].contains ("tool"));
    EXPECT_TRUE (log.messages[0].contains ("retrying"));
    manager.failOpens = false;
    checkPorts (manager, devices);
    EXPECT_TRUE (manager.enabled.contains ("tool"));
    EXPECT_EQ (log.messages.size (), 2);
}

TEST (PlayMidiConnection, ClosesDisappearedToolPortsSoReusedIdentifiersCanReconnect)
{
    MidiDevices manager;
    manager.enabled.insert ("keyboard");
    const juce::Array<juce::MidiDeviceInfo> devices{juce::MidiDeviceInfo{"play_midi", "reused-id"}};
    checkPorts (manager, devices);
    checkPorts (manager, {});
    EXPECT_FALSE (manager.enabled.contains ("reused-id"));
    EXPECT_TRUE (manager.enabled.contains ("keyboard"));
    checkPorts (manager, devices);
    EXPECT_EQ (manager.opened.size (), 2u);
}

#if JUCE_MAC
namespace
{
class VirtualMidiSource
{
public:
    VirtualMidiSource () = default;
    ~VirtualMidiSource ()
    {
        close ();
        if (client != 0)
            MIDIClientDispose (client);
    }

    OSStatus open (const juce::String& name)
    {
        if (client == 0)
        {
            const auto result = MIDIClientCreate (CFSTR ("Juzi MIDI regression"), nullptr, nullptr, &client);
            if (result != noErr)
                return result;
        }
        const auto cfName = name.toCFString ();
        const auto result = MIDISourceCreate (client, cfName, &source);
        CFRelease (cfName);
        return result;
    }

    void close ()
    {
        if (source != 0)
            MIDIEndpointDispose (source);
        source = 0;
    }

    OSStatus sendNote ()
    {
        MIDIPacketList packets{};
        auto* packet = MIDIPacketListInit (&packets);
        const Byte note[]{0x90, 60, 100};
        MIDIPacketListAdd (&packets, sizeof (packets), packet, 0, sizeof (note), note);
        return MIDIReceived (source, &packets);
    }

private:
    MIDIClientRef client = 0;
    MIDIEndpointRef source = 0;
    JUCE_DECLARE_NON_COPYABLE (VirtualMidiSource)
};
} // namespace

class PlayMidiConnectionOrderTest : public ::testing::TestWithParam<bool>
{
};

TEST_P (PlayMidiConnectionOrderTest, TimerEnablesRealVirtualMidiAndReconnects)
{
    struct MidiCapture final : juce::MidiInputCallback
    {
        explicit MidiCapture (juce::String name) : portName (std::move (name)) {}
        const juce::String portName;
        std::atomic<int> notes{0};
        void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message) override
        {
            if (source->getName () == portName && message.isNoteOn ())
                ++notes;
        }
    } capture ("play_midi:juzi-test-" + juce::Uuid ().toString ());
    VirtualMidiSource output;
    if (GetParam ())
        ASSERT_EQ (output.open (capture.portName), noErr);

    juce::AudioDeviceManager manager;
    manager.addMidiInputDeviceCallback ({}, &capture);
    juzi::PlayMidiConnection connection (manager);
    if (!GetParam ())
        ASSERT_EQ (output.open (capture.portName), noErr);
    const auto findPort = [&capture]
    {
        for (const auto& device : juce::MidiInput::getAvailableDevices ())
            if (device.name == capture.portName)
                return device.identifier;
        return juce::String{};
    };
    const auto waitForPort = [&findPort]
    {
        for (int attempt = 0; attempt < 100; ++attempt)
        {
            const auto identifier = findPort ();
            if (identifier.isNotEmpty ())
                return identifier;
            juzi::test::ui::pumpMessages (20);
        }
        return juce::String{};
    };
    const auto firstId = waitForPort ();
    juce::StringArray names;
    for (const auto& device : juce::MidiInput::getAvailableDevices ())
        names.add (device.name);
    ASSERT_FALSE (firstId.isEmpty ()) << names.joinIntoString (", ").toStdString ();
    juzi::test::ui::pumpMessages (1200);
    EXPECT_TRUE (manager.isMidiInputDeviceEnabled (firstId));
    EXPECT_EQ (output.sendNote (), noErr);
    juzi::test::ui::pumpMessages (100);
    EXPECT_EQ (capture.notes.load (), 1);
    output.close ();
    juzi::test::ui::pumpMessages (1200);
    ASSERT_EQ (output.open (capture.portName), noErr);
    const auto nextId = waitForPort ();
    ASSERT_FALSE (nextId.isEmpty ());
    juzi::test::ui::pumpMessages (1200);
    EXPECT_TRUE (manager.isMidiInputDeviceEnabled (nextId));
    EXPECT_EQ (output.sendNote (), noErr);
    juzi::test::ui::pumpMessages (100);
    EXPECT_EQ (capture.notes.load (), 2);
}

INSTANTIATE_TEST_SUITE_P (BothStartupOrders, PlayMidiConnectionOrderTest, ::testing::Bool ());

TEST (PlayMidiConnection, OnlyTheStandaloneEditorOwnsConnectionRetries)
{
    const auto portName = "play_midi:editor-test-" + juce::Uuid ().toString ();
    VirtualMidiSource output;
    ASSERT_EQ (output.open (portName), noErr);
    juce::StandalonePluginHolder holder (nullptr, false);
    juce::String identifier;
    for (int attempt = 0; attempt < 100 && identifier.isEmpty (); ++attempt)
    {
        juzi::test::ui::pumpMessages (20);
        for (const auto& device : juce::MidiInput::getAvailableDevices ())
            if (device.name == portName)
                identifier = device.identifier;
    }
    ASSERT_FALSE (identifier.isEmpty ());

    juzi::PluginProcessor hostedProcessor;
    std::unique_ptr<juce::AudioProcessorEditor> hostedEditor (hostedProcessor.createEditor ());
    juzi::test::ui::pumpMessages (1200);
    EXPECT_FALSE (holder.deviceManager.isMidiInputDeviceEnabled (identifier));

    auto* standaloneProcessor = dynamic_cast<juzi::PluginProcessor*> (holder.processor.get ());
    ASSERT_NE (standaloneProcessor, nullptr);
    std::unique_ptr<juce::AudioProcessorEditor> editor (standaloneProcessor->createEditor ());
    juzi::test::ui::pumpMessages (1200);
    EXPECT_TRUE (holder.deviceManager.isMidiInputDeviceEnabled (identifier));

    editor.reset ();
    EXPECT_TRUE (holder.deviceManager.isMidiInputDeviceEnabled (identifier));
    holder.deviceManager.setMidiInputDeviceEnabled (identifier, false);
    juzi::test::ui::pumpMessages (1200);
    EXPECT_FALSE (holder.deviceManager.isMidiInputDeviceEnabled (identifier));

    editor.reset (standaloneProcessor->createEditor ());
    juzi::test::ui::pumpMessages (1200);
    EXPECT_TRUE (holder.deviceManager.isMidiInputDeviceEnabled (identifier));
}
#endif
