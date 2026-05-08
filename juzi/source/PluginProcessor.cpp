#include "../include/PluginProcessor.h"
#include "../include/PluginEditor.h"
#include "../include/SynthSound.h"
#include "../include/SynthVoice.h"

namespace juzi
{

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties()
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
    keyboardState(),
    apvts (*this, nullptr, "Parameters", Parameters::createParameterLayout()),
    parameters (apvts)
{
    for (int i = 0; i < numVoices; ++i)
        synthesiser.addVoice (new SynthVoice());

    synthesiser.addSound (new SynthSound());
}

void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);
    keyboardState.reset();

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        // JW: dynamic_cast<> is bad practice in C++
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i)))
            voice->prepareFilter (sampleRate, samplesPerBlock);
    }

    for (auto& osc : displayOscillators)
    {
        osc.setSampleRate (sampleRate);
        osc.reset();
    }

    lfoDisplayBuf.setSize (1, samplesPerBlock);
}

void PluginProcessor::releaseResources() {}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    auto currentFilterType = static_cast<FilterType> (parameters.filterType.getIndex());
    auto currentCutoff     = parameters.cutoff.get();

    std::array<std::array<float, numModDests>, numModSources> modAmounts;

    // JW: I prefer using std::views::iota; it's a lot harder to get it wrong
    // for (const auto s : std::views::iota(0u, numModSources)) {
    // Same for all other loops
    for (size_t s = 0; s < numModSources; ++s)
        for (size_t d = 0; d < numModDests; ++d)
            modAmounts[s][d] = parameters.mod[s][d]->get();

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        // JW: dynamic_casts<> are considered very slow. I'd be cautious it putting it in processBlock()
        // Since you clearly need strongly-typed SynthVoices, I suggest allocating them, retrieving a reference to them, and then passing them to Synthesiser
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i)))
        {
            for (size_t e = 0; e < numAdsrs; ++e)
                voice->setAdsrParameters (e, parameters.adsrs[e].get());

            voice->setModAmounts (modAmounts);

            for (size_t l = 0; l < numLfos; ++l)
            {
                auto& lfo = voice->getLfo (l);
                lfo.setRate (parameters.lfos[l].rate->get());
                lfo.setDepth (parameters.lfos[l].depth->get());
                lfo.setShape (static_cast<WaveShape> (parameters.lfos[l].shape->getIndex()));
            }

            for (size_t o = 0; o < numOscs; ++o)
                voice->setOscWaveShape (o, static_cast<WaveShape> (parameters.oscs[o].shape->getIndex()));

            voice->setMixLevels (parameters.oscs[0].level->get(), parameters.oscs[1].level->get(), parameters.noiseLevel.get());
            voice->setFilterType     (currentFilterType);
            voice->setCutoffFrequency (currentCutoff);
        }
    }

    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());
    buffer.applyGain (parameters.outputVolume.get());

    // --- Oscilloscope push (left channel) ---
    if (auto* vis = oscVisualiser.load())
        vis->pushSamples (buffer.getReadPointer (0), buffer.getNumSamples());

    // --- LFO display push ---
    // JW: Resizing a buffer in processBlock() is a big no-no in audio plugins. processBlock() runs on the audio thread, which is a real-time thread and memory allocations are not real-time safe. Pre-allocate this memory in prepareToPlay().
    lfoDisplayBuf.setSize (1, buffer.getNumSamples(), false, false, true);
    for (size_t l = 0; l < numLfos; ++l)
    {
        if (auto* vis = lfoVisualisers[l].load())
        {
            auto& osc = displayOscillators[l];
            osc.setShape  (static_cast<WaveShape> (parameters.lfos[l].shape->getIndex()));
            osc.setFrequency (static_cast<double> (parameters.lfos[l].rate->get()));

            auto* data = lfoDisplayBuf.getWritePointer (0);
            for (int s = 0; s < buffer.getNumSamples(); ++s)
                data[s] = osc.getNextSample();

            // JW: Calling AudioVisualiserComponent::pushBuffer() from the audio thread creates a race condition, because the "pushed" data is read on the GUI thread and the AudioVisualiserComponent has no synchronization mechanism. The same holds for the LFO visualization.
            // JW: What if the user closes the Editor exactly at this spot? Then vis is nullptr and  the following line is Undefined Behavior (very bad). Again, Editor should depend on the Processor, not the other way around.
            vis->pushBuffer (lfoDisplayBuf);
        }
    }
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

bool PluginProcessor::hasEditor() const { return true; }

const juce::String PluginProcessor::getName() const { return "Juzi"; }

bool PluginProcessor::acceptsMidi() const { return true; }
bool PluginProcessor::producesMidi() const { return false; }
bool PluginProcessor::isMidiEffect() const { return false; }
double PluginProcessor::getTailLengthSeconds() const { return 0.0; }

int PluginProcessor::getNumPrograms() { return 1; }
int PluginProcessor::getCurrentProgram() { return 0; }
void PluginProcessor::setCurrentProgram (int /*index*/) {}
const juce::String PluginProcessor::getProgramName (int /*index*/) { return {}; }
void PluginProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/) {}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    auto xml = state.createXml();
    copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

} // namespace juzi

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new juzi::PluginProcessor();
}
