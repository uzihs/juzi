#include "SynthHarness.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace juzi::test
{

TemporaryDirectory::TemporaryDirectory () : directory (juce::File::createTempFile ("juzi-test"))
{
    directory.createDirectory ();
}

TemporaryDirectory::~TemporaryDirectory ()
{
    directory.deleteRecursively ();
}

TimedMidi noteOn (double timeSeconds, int note, float velocity, int channel)
{
    return {timeSeconds, juce::MidiMessage::noteOn (channel, note, velocity)};
}

TimedMidi noteOff (double timeSeconds, int note, int channel)
{
    return {timeSeconds, juce::MidiMessage::noteOff (channel, note)};
}

TimedMidi controller (double timeSeconds, int controllerNumber, int value, int channel)
{
    return {timeSeconds, juce::MidiMessage::controllerEvent (channel, controllerNumber, value)};
}

TimedMidi pitchWheel (double timeSeconds, int position, int channel)
{
    return {timeSeconds, juce::MidiMessage::pitchWheel (channel, position)};
}

SynthHarness::SynthHarness (double rate, int size) : processor (std::make_unique<PluginProcessor> ())
{
    processor->presetManager.setPresetsDirectory (presetsDirectory.getFile ());
    midiScratch.ensureSize (8192);
    prepare (rate, size);
}

SynthHarness::~SynthHarness ()
{
    processor->releaseResources ();
}

void SynthHarness::prepare (double newSampleRate, int newBlockSize)
{
    sampleRate = newSampleRate;
    blockSize = newBlockSize;
    processor->setRateAndBufferSizeDetails (sampleRate, blockSize);
    processor->prepareToPlay (sampleRate, blockSize);
}

juce::RangedAudioParameter& SynthHarness::getParameterObject (const juce::String& parameterId) const
{
    auto* parameter = findParameter (*processor, parameterId);
    jassert (parameter != nullptr);

    if (parameter == nullptr)
        throw std::invalid_argument (("Unknown parameter: " + parameterId).toStdString ());

    return *parameter;
}

void SynthHarness::setParameter (const juce::String& parameterId, float plainValue)
{
    auto& parameter = getParameterObject (parameterId);
    parameter.setValueNotifyingHost (parameter.convertTo0to1 (plainValue));
}

float SynthHarness::getParameter (const juce::String& parameterId) const
{
    auto& parameter = getParameterObject (parameterId);
    return parameter.convertFrom0to1 (parameter.getValue ());
}

void SynthHarness::setChoice (const juce::String& parameterId, int index)
{
    setParameter (parameterId, static_cast<float> (index));
}

void SynthHarness::setAllParametersToDefaults ()
{
    for (auto* parameter : processor->getParameters ())
        parameter->setValueNotifyingHost (parameter->getDefaultValue ());
}

bool SynthHarness::loadFactoryPreset (const juce::String& name)
{
    auto& presets = processor->presetManager;
    const auto names = presets.getPresetNames ();

    for (int i = 0; i < presets.getNumInternalPresets (); ++i)
        if (names[i] == name)
            return presets.loadPreset (i);

    return false;
}

void SynthHarness::loadInit ()
{
    const auto loaded = loadFactoryPreset ("Init");
    jassert (loaded);

    if (!loaded)
        throw std::runtime_error ("The Init preset is missing");
}

int SynthHarness::secondsToSamples (double seconds) const
{
    return static_cast<int> (std::lround (seconds * sampleRate));
}

juce::AudioBuffer<float> SynthHarness::render (double seconds, const std::vector<TimedMidi>& events)
{
    return renderWithBlockSizes (seconds, events, {blockSize});
}

juce::AudioBuffer<float> SynthHarness::renderWithBlockSizes (double seconds, const std::vector<TimedMidi>& events,
                                                             const std::vector<int>& blockSizes)
{
    jassert (!blockSizes.empty ());

    const auto totalSamples = secondsToSamples (seconds);
    juce::AudioBuffer<float> output (2, totalSamples);
    output.clear ();

    auto sorted = events;
    std::stable_sort (sorted.begin (), sorted.end (),
                      [] (const TimedMidi& a, const TimedMidi& b) { return a.timeSeconds < b.timeSeconds; });

    size_t nextEvent = 0;
    size_t blockIndex = 0;

    for (int start = 0; start < totalSamples;)
    {
        const auto requested = blockSizes[blockIndex++ % blockSizes.size ()];
        jassert (requested > 0 && requested <= blockSize);
        const auto length = std::min (std::max (requested, 1), totalSamples - start);

        midiScratch.clear ();

        while (nextEvent < sorted.size ())
        {
            const auto position = secondsToSamples (sorted[nextEvent].timeSeconds);

            if (position >= start + length)
                break;

            midiScratch.addEvent (sorted[nextEvent].message, std::max (0, position - start));
            ++nextEvent;
        }

        juce::AudioBuffer<float> block (output.getArrayOfWritePointers (), output.getNumChannels (), start, length);
        processBlock (block, midiScratch);
        start += length;
    }

    return output;
}

void SynthHarness::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    processor->processBlock (buffer, midi);
}

juce::StringArray getAllParameterIds (juce::AudioProcessor& processor)
{
    juce::StringArray ids;

    for (auto* parameter : processor.getParameters ())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
            ids.add (withId->paramID);

    return ids;
}

juce::RangedAudioParameter* findParameter (juce::AudioProcessor& processor, const juce::String& id)
{
    for (auto* parameter : processor.getParameters ())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
            ranged != nullptr && ranged->paramID == id)
            return ranged;

    return nullptr;
}

} // namespace juzi::test
