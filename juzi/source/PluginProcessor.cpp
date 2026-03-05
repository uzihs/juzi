#include "../include/PluginProcessor.h"
#include "../include/PluginEditor.h"
#include "../include/SynthSound.h"
#include "../include/SynthVoice.h"

namespace juzi
{

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties()
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < numVoices; ++i)
        synthesiser.addVoice (new SynthVoice());

    synthesiser.addSound (new SynthSound());
}

void PluginProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);
    keyboardState.reset();
}

void PluginProcessor::releaseResources() {}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());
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

void PluginProcessor::getStateInformation (juce::MemoryBlock& /*destData*/) {}
void PluginProcessor::setStateInformation (const void* /*data*/, int /*sizeInBytes*/) {}

} // namespace juzi

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new juzi::PluginProcessor();
}
