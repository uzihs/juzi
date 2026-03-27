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
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i)))
            voice->prepareFilter (sampleRate, samplesPerBlock);
    }
}

void PluginProcessor::releaseResources() {}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    auto currentWaveShape  = static_cast<WaveShape> (parameters.getWaveShape());
    auto currentFilterType = static_cast<FilterType> (parameters.getFilterType());
    auto currentCutoff     = parameters.getCutoff();

    std::array<std::array<float, numModDests>, numAdsrs> modAmounts;

    for (size_t e = 0; e < numAdsrs; ++e)
        for (size_t d = 0; d < numModDests; ++d)
            modAmounts[e][d] = parameters.getModAmount (e, d);

    std::array<std::array<float, numModDests>, numLfos> lfoModAmounts;

    for (size_t l = 0; l < numLfos; ++l)
        for (size_t d = 0; d < numModDests; ++d)
            lfoModAmounts[l][d] = parameters.getLfoModAmount (l, d);

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i)))
        {
            for (size_t e = 0; e < numAdsrs; ++e)
                voice->setAdsrParameters (e, parameters.getAdsrParameters (e));

            voice->setModAmounts (modAmounts);

            for (size_t l = 0; l < numLfos; ++l)
            {
                voice->setLfoRate (l, parameters.getLfoRate (l));
                voice->setLfoDepth (l, parameters.getLfoDepth (l));
                voice->setLfoShape (l, static_cast<WaveShape> (parameters.getLfoShape (l)));
            }
            voice->setLfoModAmounts (lfoModAmounts);

            voice->setWaveShape (currentWaveShape);
            voice->setFilterType (currentFilterType);
            voice->setCutoffFrequency (currentCutoff);
        }
    }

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
