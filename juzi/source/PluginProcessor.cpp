#include "../include/PluginProcessor.h"
#include "../include/SynthSound.h"
#include "../include/SynthVoice.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <ranges>

namespace juzi
{

PluginProcessor::HeadroomSynthesiser::HeadroomSynthesiser (PluginProcessor& processor) : owner (processor) {}

void PluginProcessor::HeadroomSynthesiser::noteOn (int midiChannel, int midiNoteNumber, float velocity)
{
    juce::Synthesiser::noteOn (midiChannel, midiNoteNumber, velocity);

    if (midiChannel < 1 || midiChannel > static_cast<int> (modWheelPositions.size ()))
        return;

    juce::SynthesiserVoice* started = nullptr;
    for (auto* voice : voices)
        if (voice->getCurrentlyPlayingNote () == midiNoteNumber && voice->isPlayingChannel (midiChannel) &&
            (started == nullptr || started->wasStartedBefore (*voice)))
            started = voice;

    if (started != nullptr)
        static_cast<SynthVoice*> (started)->setModWheel (modWheelPositions[static_cast<size_t> (midiChannel - 1)]);
}

void PluginProcessor::HeadroomSynthesiser::handlePitchWheel (int midiChannel, int wheelValue)
{
    owner.pitchWheelPosition.store (wheelValue, std::memory_order_relaxed);
    juce::Synthesiser::handlePitchWheel (midiChannel, wheelValue);
}

void PluginProcessor::HeadroomSynthesiser::handleController (int midiChannel, int controllerNumber, int controllerValue)
{
    if (controllerNumber == modWheelController)
    {
        owner.modWheelPosition.store (controllerValue, std::memory_order_relaxed);
        if (midiChannel >= 1 && midiChannel <= static_cast<int> (modWheelPositions.size ()))
            modWheelPositions[static_cast<size_t> (midiChannel - 1)] = controllerValue;
    }

    juce::Synthesiser::handleController (midiChannel, controllerNumber, controllerValue);
}

void PluginProcessor::HeadroomSynthesiser::renderVoices (juce::AudioBuffer<float>& outputAudio, int startSample,
                                                         int numSamples)
{
    const auto countBufferSize = static_cast<int> (owner.activeVoiceCounts.size ());
    if (countBufferSize <= 0)
    {
        for (auto* voice : owner.voices)
            voice->setPolyphonicAttackFloor (owner.previousActiveVoiceCount > 0);
        juce::Synthesiser::renderVoices (outputAudio, startSample, numSamples);
        return;
    }

    auto* const* outputChannels = outputAudio.getArrayOfWritePointers ();

    for (int offset = 0; offset < numSamples; offset += countBufferSize)
    {
        const auto chunkStart = startSample + offset;
        const auto chunkSize = juce::jmin (countBufferSize, numSamples - offset);
        std::fill_n (owner.activeVoiceCounts.data (), chunkSize, 0);
        std::fill_n (owner.activeVoiceGains.data (), chunkSize, 0.0f);
        for (auto* voice : owner.voices)
        {
            voice->setActiveVoiceBuffers (owner.activeVoiceCounts.data (), owner.activeVoiceGains.data (), chunkStart);
            voice->setPolyphonicAttackFloor (owner.previousActiveVoiceCount > 0);
        }

        juce::Synthesiser::renderVoices (outputAudio, chunkStart, chunkSize);

        for (int sample = 0; sample < chunkSize; ++sample)
        {
            const auto activeVoices = owner.activeVoiceCounts[static_cast<size_t> (sample)];
            const auto activeVoiceGain = owner.activeVoiceGains[static_cast<size_t> (sample)];
            const auto mixLevelBound =
                activeVoices > 1 ? std::max (1.0f, owner.sourceLevelBound * activeVoiceGain) : 1.0f;
            const auto targetGain = 1.0f / mixLevelBound;
            if (targetGain < owner.polyphonyHeadroom.getCurrentValue ())
                owner.polyphonyHeadroom.setCurrentAndTargetValue (targetGain);
            else
                owner.polyphonyHeadroom.setTargetValue (targetGain);
            const auto gain = owner.polyphonyHeadroom.getNextValue ();
            for (int channel = 0; channel < outputAudio.getNumChannels (); ++channel)
                outputChannels[channel][chunkStart + sample] *= gain;
            owner.previousActiveVoiceCount = activeVoices;
        }
    }
}

void PluginProcessor::HeadroomSynthesiser::handleOnScreenMessage (const juce::MidiMessage& message)
{
    const juce::ScopedLock sl (lock);
    handleMidiEvent (message);
}

juce::SynthesiserVoice* PluginProcessor::HeadroomSynthesiser::findVoiceToSteal (juce::SynthesiserSound* soundToPlay,
                                                                                int /*midiChannel*/,
                                                                                int midiNoteNumber) const
{
    juce::SynthesiserVoice* lowest = nullptr;
    juce::SynthesiserVoice* highest = nullptr;

    for (auto* voice : voices)
    {
        if (!voice->canPlaySound (soundToPlay) || voice->isPlayingButReleased ())
            continue;

        const auto note = voice->getCurrentlyPlayingNote ();
        if (lowest == nullptr || note < lowest->getCurrentlyPlayingNote ())
            lowest = voice;
        if (highest == nullptr || note > highest->getCurrentlyPlayingNote ())
            highest = voice;
    }

    if (lowest == highest)
        highest = nullptr;

    const auto quietest = [this, soundToPlay] (auto&& shouldSteal)
    {
        juce::SynthesiserVoice* best = nullptr;
        float bestPriority = std::numeric_limits<float>::max ();

        for (auto* voice : voices)
        {
            if (!voice->canPlaySound (soundToPlay) || !shouldSteal (voice))
                continue;

            const auto* synthVoice = static_cast<const SynthVoice*> (voice);
            const auto priority = synthVoice->hasRenderedSinceStart () ? synthVoice->getLastOutputMagnitude ()
                                                                       : std::numeric_limits<float>::max ();
            const auto samePriority = !(priority < bestPriority) && !(bestPriority < priority);
            if (best == nullptr || priority < bestPriority || (samePriority && voice->wasStartedBefore (*best)))
            {
                best = voice;
                bestPriority = priority;
            }
        }

        return best;
    };

    if (auto* sameNote = quietest ([midiNoteNumber] (const auto* voice)
                                   { return voice->getCurrentlyPlayingNote () == midiNoteNumber; }))
        return sameNote;

    if (auto* released = quietest ([lowest, highest] (const auto* voice)
                                   { return voice != lowest && voice != highest && voice->isPlayingButReleased (); }))
        return released;

    if (auto* keyUp = quietest ([lowest, highest] (const auto* voice)
                                { return voice != lowest && voice != highest && !voice->isKeyDown (); }))
        return keyUp;

    if (auto* unprotected =
            quietest ([lowest, highest] (const auto* voice) { return voice != lowest && voice != highest; }))
        return unprotected;

    jassert (lowest != nullptr);
    return highest != nullptr ? highest : lowest;
}

PluginProcessor::PluginProcessor ()
    : AudioProcessor (BusesProperties ().withOutput ("Output", juce::AudioChannelSet::stereo (), true)),
      keyboardState (), apvts (*this, nullptr, "Parameters", Parameters::createParameterLayout ()), parameters (apvts),
      presetManager (apvts), synthesiser (*this)
{
    constexpr auto numVoices = 8;

    voices.reserve (numVoices);

    for (int i = 0; i < numVoices; ++i)
    {
        auto voice = std::make_unique<SynthVoice> ();
        voices.push_back (voice.get ());
        synthesiser.addVoice (voice.release ());
    }

    synthesiser.addSound (std::make_unique<SynthSound> ().release ());
}

void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);
    keyboardState.reset ();

    constexpr double smoothingTimeSeconds = 0.01;
    outputGain.reset (sampleRate, smoothingTimeSeconds);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (parameters.outputVolume.get ()));

    constexpr auto limiterReleaseSeconds = 0.05;
    outputLimiterGain = 1.0f;
    outputLimiterReleaseCoefficient = static_cast<float> (std::exp (-1.0 / (limiterReleaseSeconds * sampleRate)));

    for (auto* voice : voices)
        voice->prepareFilter (sampleRate, samplesPerBlock);

    polyphonyHeadroom.reset (sampleRate, polyphonyHeadroomRampSeconds);
    polyphonyHeadroom.setCurrentAndTargetValue (1.0f);
    previousActiveVoiceCount = 0;
    activeVoiceCounts.resize (static_cast<size_t> (juce::jmax (1, samplesPerBlock)));
    activeVoiceGains.resize (static_cast<size_t> (juce::jmax (1, samplesPerBlock)));

    for (auto& osc : displayOscillators)
    {
        osc.setSampleRate (sampleRate);
        osc.reset ();
    }

    lfoDisplayBuf.setSize (1, juce::jmax (1, samplesPerBlock));
}

void PluginProcessor::releaseResources () {}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear ();

    auto currentFilterType = static_cast<FilterType> (parameters.filterType.getIndex ());
    auto currentCutoff = parameters.cutoff.get ();

    std::array<std::array<float, numModDests>, numModSources> modAmounts;

    for (const auto s : std::views::iota (size_t{0}, static_cast<size_t> (numModSources)))
        for (const auto d : std::views::iota (size_t{0}, static_cast<size_t> (numModDests)))
            modAmounts[s][d] = parameters.mod[s][d]->get ();

    const auto osc1Level = parameters.oscs[0].level->get ();
    const auto osc2Level = parameters.oscs[1].level->get ();
    const auto noiseLevel = parameters.noiseLevel.get ();
    sourceLevelBound = osc1Level + osc2Level + noiseLevel;

    for (auto* voice : voices)
    {
        voice->setModAmounts (modAmounts);

        for (size_t e = 0; e < numAdsrs; ++e)
            voice->setAdsrParameters (e, parameters.adsrs[e].get ());

        for (size_t l = 0; l < numLfos; ++l)
        {
            auto& lfo = voice->getLfo (l);
            lfo.setRate (parameters.lfos[l].rate->get ());
            lfo.setDepth (parameters.lfos[l].depth->get ());
            lfo.setShape (static_cast<WaveShape> (parameters.lfos[l].shape->getIndex ()));
        }

        for (size_t o = 0; o < numOscs; ++o)
            voice->setOscWaveShape (o, static_cast<WaveShape> (parameters.oscs[o].shape->getIndex ()));

        voice->setMixLevels (osc1Level, osc2Level, noiseLevel);
        voice->setFilterType (currentFilterType);
        voice->setCutoffFrequency (currentCutoff);
    }

    const auto targetGain = juce::Decibels::decibelsToGain (parameters.outputVolume.get ());
    if (std::ranges::any_of (voices, [] (const auto* voice) { return voice->isVoiceActive (); }))
        outputGain.setTargetValue (targetGain);
    else
        outputGain.setCurrentAndTargetValue (targetGain);

    if (const auto position = pendingPitchWheel.exchange (noPendingWheelMove); position != noPendingWheelMove)
        synthesiser.handleOnScreenMessage (juce::MidiMessage::pitchWheel (1, position));
    if (const auto value = pendingModWheel.exchange (noPendingWheelMove); value != noPendingWheelMove)
        synthesiser.handleOnScreenMessage (juce::MidiMessage::controllerEvent (1, modWheelController, value));

    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples (), true);
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples ());
    for (int sample = 0; sample < buffer.getNumSamples (); ++sample)
    {
        const auto gain = outputGain.getNextValue ();
        for (int channel = 0; channel < buffer.getNumChannels (); ++channel)
            buffer.setSample (channel, sample, buffer.getSample (channel, sample) * gain);
    }

    for (int sample = 0; sample < buffer.getNumSamples (); ++sample)
    {
        float peak = 0.0f;
        for (int channel = 0; channel < buffer.getNumChannels (); ++channel)
            peak = std::max (peak, std::abs (buffer.getSample (channel, sample)));

        const auto limiterTarget = peak > 1.0f ? 1.0f / peak : 1.0f;
        if (limiterTarget < outputLimiterGain)
            outputLimiterGain = limiterTarget;
        else
            outputLimiterGain = limiterTarget + outputLimiterReleaseCoefficient * (outputLimiterGain - limiterTarget);

        for (int channel = 0; channel < buffer.getNumChannels (); ++channel)
            buffer.setSample (channel, sample, buffer.getSample (channel, sample) * outputLimiterGain);
    }

    // --- Oscilloscope push (left channel) ---
    if (buffer.getNumChannels () > 0)
        oscDisplaySamples.pushSamples (buffer.getReadPointer (0), buffer.getNumSamples ());

    // --- LFO display push ---
    for (size_t l = 0; l < numLfos; ++l)
    {
        auto& osc = displayOscillators[l];
        osc.setShape (static_cast<WaveShape> (parameters.lfos[l].shape->getIndex ()));
        osc.setFrequency (static_cast<double> (parameters.lfos[l].rate->get ()));

        const auto displayBufferSize = lfoDisplayBuf.getNumSamples ();
        jassert (displayBufferSize > 0);
        if (displayBufferSize <= 0)
            continue;
        auto* data = lfoDisplayBuf.getWritePointer (0);

        for (int remaining = buffer.getNumSamples (); remaining > 0;)
        {
            const auto numSamples = juce::jmin (remaining, displayBufferSize);
            for (int s = 0; s < numSamples; ++s)
                data[s] = osc.getNextSample ();

            lfoDisplaySamples[l].pushSamples (data, numSamples);
            remaining -= numSamples;
        }

        lfoDisplayPhase[l].store (static_cast<float> (osc.getNormalisedPhase ()), std::memory_order_relaxed);
    }
}

bool PluginProcessor::hasEditor () const
{
    return true;
}

const juce::String PluginProcessor::getName () const
{
    return "Juzi";
}

bool PluginProcessor::acceptsMidi () const
{
    return true;
}
bool PluginProcessor::producesMidi () const
{
    return false;
}
bool PluginProcessor::isMidiEffect () const
{
    return false;
}
double PluginProcessor::getTailLengthSeconds () const
{
    return 0.0;
}

int PluginProcessor::getNumPrograms ()
{
    return 1;
}
int PluginProcessor::getCurrentProgram ()
{
    return 0;
}
void PluginProcessor::setCurrentProgram (int /*index*/) {}
const juce::String PluginProcessor::getProgramName (int /*index*/)
{
    return {};
}
void PluginProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/) {}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState ();
    Parameters::markOutputVolumeStateCurrent (state);
    auto xml = state.createXml ();
    copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // The standalone wrapper auto-restores last-session state on every launch,
    // which would defeat starting on the "Init" preset. Skip it for standalone;
    // hosts (DAWs) still get proper session recall.
    if (wrapperType == wrapperType_Standalone)
        return;

    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr)
    {
        if (xml->hasTagName (apvts.state.getType ()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            Parameters::migrateLegacyOutputVolumeState (state);
            apvts.replaceState (state);
            presetManager.clearCurrentSelection ();
        }
    }
}

void PluginProcessor::setOnScreenPitchWheel (int position) noexcept
{
    position = juce::jlimit (0, 16383, position);
    pitchWheelPosition.store (position, std::memory_order_relaxed);
    pendingPitchWheel.store (position);
}

void PluginProcessor::setOnScreenModWheel (int value) noexcept
{
    value = juce::jlimit (0, 127, value);
    modWheelPosition.store (value, std::memory_order_relaxed);
    pendingModWheel.store (value);
}

} // namespace juzi

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter ()
{
    return std::make_unique<juzi::PluginProcessor> ().release ();
}
