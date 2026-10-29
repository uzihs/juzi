#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <bitset>
#include <memory>
#include <vector>

namespace juzi::test
{

class SynthHarness;

// A MIDI message as it arrived from the operating system, timed from LiveMidiHost::open().
// The processor gets it in the block that starts at audio sample `sampleIndex`.
struct ReceivedMidi
{
    double timeSeconds = 0.0;
    int sampleIndex = 0;
    juce::MidiMessage message;
};

// Hosts a processor the way the standalone app does: a juce::MidiInput feeds a
// juce::AudioProcessorPlayer, and an audio device drives the player block by block. The
// device is a stand-in that calls the player at real-time pace from its own thread, so no
// sound card is needed. Everything the processor received, played and showed on its
// on-screen keyboard is recorded for the test to check.
class LiveMidiHost final : private juce::MidiInputCallback, private juce::Thread
{
public:
    using HeldKeys = std::bitset<128>;

    explicit LiveMidiHost (SynthHarness& harness, double capacitySeconds = 30.0);
    ~LiveMidiHost () override;

    // Finds a MIDI input whose name contains portName (polling until timeoutMs), opens it and
    // starts the audio thread. Returns false if no such input appeared.
    bool open (const juce::String& portName, int timeoutMs);
    void close ();

    // Waits (pumping the message loop, so an attached editor keeps running) until at least
    // `count` messages have arrived. Returns false on timeout.
    bool waitForMidi (size_t count, int timeoutMs) const;
    // Waits for `seconds` of real time while pumping the message loop.
    static void waitFor (double seconds);

    std::vector<ReceivedMidi> getReceivedMidi () const;
    std::vector<juce::MidiMessage> getReceivedNotes () const; // note on/off messages only

    // The audio rendered so far, and the on-screen keyboard's held keys after each block.
    juce::AudioBuffer<float> getAudio () const;
    std::vector<HeldKeys> getHeldKeysPerBlock () const;
    HeldKeys getHeldKeys () const;

    // Seconds since open(), on the clock ReceivedMidi::timeSeconds uses.
    double secondsSinceOpen () const;
    double getSampleRate () const noexcept { return sampleRate; }
    int getBlockSize () const noexcept { return blockSize; }
    const juce::String& getOpenedDeviceName () const noexcept { return deviceName; }

private:
    class Device;

    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message) override;
    void run () override;
    void renderBlock ();

    SynthHarness& harness;
    const double sampleRate;
    const int blockSize;

    std::unique_ptr<Device> device;
    juce::AudioProcessorPlayer player;
    std::unique_ptr<juce::MidiInput> input;
    juce::String deviceName;
    double openedAtMs = 0.0;
    bool playerStarted = false;

    juce::AudioBuffer<float> blockBuffer;
    juce::AudioBuffer<float> recording;
    std::array<float*, 2> recordingChannels{};
    std::atomic<int> recordedSamples{0};
    std::vector<HeldKeys> heldKeys;
    std::atomic<size_t> recordedBlocks{0};

    juce::CriticalSection midiLock;
    std::vector<ReceivedMidi> received;

    JUCE_DECLARE_NON_COPYABLE (LiveMidiHost)
    JUCE_DECLARE_NON_MOVEABLE (LiveMidiHost)
};

// True when this machine can create virtual MIDI ports: CoreMIDI on macOS, the ALSA
// sequencer (/dev/snd/seq) on Linux.
bool midiSystemAvailable ();

} // namespace juzi::test
