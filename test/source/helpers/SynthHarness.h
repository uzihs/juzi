#pragma once

#include <juzi/juzi.h>

#include <memory>
#include <vector>

namespace juzi::test
{

// A uniquely named directory under the system temp folder, deleted on destruction.
class TemporaryDirectory
{
public:
    TemporaryDirectory ();
    ~TemporaryDirectory ();

    const juce::File& getFile () const noexcept { return directory; }

private:
    juce::File directory;

    JUCE_DECLARE_NON_COPYABLE (TemporaryDirectory)
    JUCE_DECLARE_NON_MOVEABLE (TemporaryDirectory)
};

// A MIDI message scheduled at an absolute time (seconds from the start of a render).
struct TimedMidi
{
    double timeSeconds = 0.0;
    juce::MidiMessage message;
};

TimedMidi noteOn (double timeSeconds, int note, float velocity = 1.0f, int channel = 1);
TimedMidi noteOff (double timeSeconds, int note, int channel = 1);
TimedMidi controller (double timeSeconds, int controllerNumber, int value, int channel = 1);
TimedMidi pitchWheel (double timeSeconds, int position, int channel = 1);

// Wraps a PluginProcessor the way a host would: prepares it, feeds parameter changes and
// sample-accurate MIDI, and renders audio offline. User presets are redirected to a private
// temporary directory, so tests never read or write the developer's real presets.
class SynthHarness
{
public:
    explicit SynthHarness (double sampleRate = 48000.0, int blockSize = 256);
    ~SynthHarness ();

    PluginProcessor& getProcessor () noexcept { return *processor; }
    double getSampleRate () const noexcept { return sampleRate; }
    int getBlockSize () const noexcept { return blockSize; }
    const juce::File& getPresetsDirectory () const noexcept { return presetsDirectory.getFile (); }

    void prepare (double newSampleRate, int newBlockSize);

    // Plain (denormalised) parameter values, e.g. 2000.0f for a 2 kHz cutoff.
    void setParameter (const juce::String& parameterId, float plainValue);
    float getParameter (const juce::String& parameterId) const;
    void setChoice (const juce::String& parameterId, int index);
    void setAllParametersToDefaults ();

    // Loads a factory preset by name; returns false if no such preset exists.
    bool loadFactoryPreset (const juce::String& name);

    // Loads the Init preset: the clean starting point for DSP tests (one sine oscillator, ADSR 1
    // on the VCA, filter off). Throws if it is missing.
    void loadInit ();

    int secondsToSamples (double seconds) const;

    // Renders `seconds` of audio in blocks of getBlockSize(). Events are delivered at their
    // exact sample positions.
    juce::AudioBuffer<float> render (double seconds, const std::vector<TimedMidi>& events = {});

    // Same, but cycles through the given block sizes (each must be <= the prepared size).
    juce::AudioBuffer<float> renderWithBlockSizes (double seconds, const std::vector<TimedMidi>& events,
                                                   const std::vector<int>& blockSizes);

    // Processes one block exactly like a host callback.
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi);

private:
    juce::RangedAudioParameter& getParameterObject (const juce::String& parameterId) const;

    TemporaryDirectory presetsDirectory;
    std::unique_ptr<PluginProcessor> processor;
    double sampleRate = 48000.0;
    int blockSize = 256;
    juce::MidiBuffer midiScratch;

    JUCE_DECLARE_NON_COPYABLE (SynthHarness)
    JUCE_DECLARE_NON_MOVEABLE (SynthHarness)
};

// All parameter IDs of the plug-in, in layout order.
juce::StringArray getAllParameterIds (juce::AudioProcessor& processor);

// The processor's parameter with the given ID, or nullptr.
juce::RangedAudioParameter* findParameter (juce::AudioProcessor& processor, const juce::String& id);

} // namespace juzi::test
