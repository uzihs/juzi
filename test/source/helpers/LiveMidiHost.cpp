#include "LiveMidiHost.h"

#include "SynthHarness.h"
#include "UiDriver.h"

#include <array>
#include <cmath>

namespace juzi::test
{

// The minimal audio device AudioProcessorPlayer needs: it reports a stereo output at the
// host's sample rate and block size. LiveMidiHost's thread plays the role of its callback.
class LiveMidiHost::Device final : public juce::AudioIODevice
{
public:
    Device (double rate, int size)
        : AudioIODevice ("Live MIDI test device", "Test"), sampleRate (rate), blockSize (size)
    {
    }

    juce::StringArray getOutputChannelNames () override { return {"Left", "Right"}; }
    juce::StringArray getInputChannelNames () override { return {}; }
    juce::Array<double> getAvailableSampleRates () override { return {sampleRate}; }
    juce::Array<int> getAvailableBufferSizes () override { return {blockSize}; }
    int getDefaultBufferSize () override { return blockSize; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
    void close () override {}
    bool isOpen () override { return true; }
    void start (juce::AudioIODeviceCallback*) override {}
    void stop () override {}
    bool isPlaying () override { return true; }
    juce::String getLastError () override { return {}; }
    int getCurrentBufferSizeSamples () override { return blockSize; }
    double getCurrentSampleRate () override { return sampleRate; }
    int getCurrentBitDepth () override { return 32; }
    juce::BigInteger getActiveOutputChannels () const override { return juce::BigInteger (0b11); }
    juce::BigInteger getActiveInputChannels () const override { return {}; }
    int getOutputLatencyInSamples () override { return 0; }
    int getInputLatencyInSamples () override { return 0; }

private:
    double sampleRate;
    int blockSize;
};

LiveMidiHost::LiveMidiHost (SynthHarness& h, double capacitySeconds)
    : juce::Thread ("Live MIDI test audio"), harness (h), sampleRate (h.getSampleRate ()),
      blockSize (h.getBlockSize ()), device (std::make_unique<Device> (sampleRate, blockSize)),
      blockBuffer (2, blockSize), recording (2, static_cast<int> (std::ceil (capacitySeconds * sampleRate)))
{
    recording.clear ();
    // Taken once here: AudioBuffer's write accessors update its state, which the test
    // thread reads while the audio thread records.
    recordingChannels = {recording.getWritePointer (0), recording.getWritePointer (1)};
    heldKeys.resize (static_cast<size_t> (recording.getNumSamples () / blockSize) + 1);
    received.reserve (4096);
}

LiveMidiHost::~LiveMidiHost ()
{
    close ();
}

bool midiSystemAvailable ()
{
#if JUCE_MAC
    return true;
#elif JUCE_LINUX
    return juce::File ("/dev/snd/seq").exists ();
#else
    return false;
#endif
}

bool LiveMidiHost::open (const juce::String& portName, int timeoutMs)
{
    const auto deadline = juce::Time::getMillisecondCounterHiRes () + timeoutMs;
    juce::MidiDeviceInfo found;
    while (found.identifier.isEmpty ())
    {
        for (const auto& info : juce::MidiInput::getAvailableDevices ())
            if (info.name.contains (portName))
                found = info;

        if (found.identifier.isEmpty ())
        {
            if (juce::Time::getMillisecondCounterHiRes () > deadline)
                return false;
            waitFor (0.05);
        }
    }

    player.setProcessor (&harness.getProcessor ());
    player.audioDeviceAboutToStart (device.get ());
    playerStarted = true;

    openedAtMs = juce::Time::getMillisecondCounterHiRes ();
    input = juce::MidiInput::openDevice (found.identifier, this);
    if (input == nullptr)
        return false;
    deviceName = found.name;
    input->start ();
    startThread (juce::Thread::Priority::highest);
    return true;
}

void LiveMidiHost::close ()
{
    if (input != nullptr)
    {
        input->stop ();
        input.reset ();
    }
    stopThread (2000);
    if (playerStarted)
    {
        player.audioDeviceStopped ();
        player.setProcessor (nullptr);
        playerStarted = false;
    }
}

double LiveMidiHost::secondsSinceOpen () const
{
    return (juce::Time::getMillisecondCounterHiRes () - openedAtMs) * 0.001;
}

void LiveMidiHost::handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message)
{
    {
        const juce::ScopedLock lock (midiLock);
        received.push_back ({secondsSinceOpen (), recordedSamples.load (std::memory_order_acquire), message});
    }
    player.handleIncomingMidiMessage (source, message);
}

void LiveMidiHost::run ()
{
    const double blockMs = 1000.0 * blockSize / sampleRate;
    auto next = juce::Time::getMillisecondCounterHiRes ();

    while (!threadShouldExit ())
    {
        renderBlock ();
        next += blockMs;
        const auto now = juce::Time::getMillisecondCounterHiRes ();
        if (next > now + 1.0)
            wait (static_cast<int> (next - now));
        else if (now - next > 100.0)
            next = now; // fell far behind (e.g. a stalled machine): don't race to catch up
    }
}

void LiveMidiHost::renderBlock ()
{
    std::array<float*, 2> outputs{blockBuffer.getWritePointer (0), blockBuffer.getWritePointer (1)};
    player.audioDeviceIOCallbackWithContext (nullptr, 0, outputs.data (), 2, blockSize, {});

    const int start = recordedSamples.load (std::memory_order_relaxed);
    const int count = std::min (blockSize, recording.getNumSamples () - start);
    if (count <= 0)
        return;

    for (size_t channel = 0; channel < 2; ++channel)
        juce::FloatVectorOperations::copy (recordingChannels[channel] + start, outputs[channel], count);

    const auto block = recordedBlocks.load (std::memory_order_relaxed);
    auto& state = harness.getProcessor ().keyboardState;
    for (int note = 0; note < 128; ++note)
        heldKeys[block].set (static_cast<size_t> (note), state.isNoteOnForChannels (0xffff, note));

    recordedBlocks.store (block + 1, std::memory_order_release);
    recordedSamples.store (start + count, std::memory_order_release);
}

void LiveMidiHost::waitFor (double seconds)
{
    const auto deadline = juce::Time::getMillisecondCounterHiRes () + seconds * 1000.0;
    while (juce::Time::getMillisecondCounterHiRes () < deadline)
        ui::pumpMessages (10);
}

bool LiveMidiHost::waitForMidi (size_t count, int timeoutMs) const
{
    const auto deadline = juce::Time::getMillisecondCounterHiRes () + timeoutMs;
    for (;;)
    {
        {
            const juce::ScopedLock lock (midiLock);
            if (received.size () >= count)
                return true;
        }
        if (juce::Time::getMillisecondCounterHiRes () > deadline)
            return false;
        waitFor (0.01);
    }
}

std::vector<ReceivedMidi> LiveMidiHost::getReceivedMidi () const
{
    const juce::ScopedLock lock (midiLock);
    return received;
}

std::vector<juce::MidiMessage> LiveMidiHost::getReceivedNotes () const
{
    std::vector<juce::MidiMessage> notes;
    for (const auto& r : getReceivedMidi ())
        if (r.message.isNoteOnOrOff ())
            notes.push_back (r.message);
    return notes;
}

juce::AudioBuffer<float> LiveMidiHost::getAudio () const
{
    const int count = recordedSamples.load (std::memory_order_acquire);
    juce::AudioBuffer<float> audio (2, count);
    for (size_t channel = 0; channel < 2; ++channel)
        audio.copyFrom (static_cast<int> (channel), 0, recordingChannels[channel], count);
    return audio;
}

std::vector<LiveMidiHost::HeldKeys> LiveMidiHost::getHeldKeysPerBlock () const
{
    const auto count = recordedBlocks.load (std::memory_order_acquire);
    return {heldKeys.begin (), heldKeys.begin () + static_cast<std::ptrdiff_t> (count)};
}

LiveMidiHost::HeldKeys LiveMidiHost::getHeldKeys () const
{
    const auto count = recordedBlocks.load (std::memory_order_acquire);
    return count == 0 ? HeldKeys{} : heldKeys[count - 1];
}

} // namespace juzi::test
