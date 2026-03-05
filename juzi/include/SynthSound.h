#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace juzi
{

class SynthSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int /*midiNoteNumber*/) override { return true; }
    bool appliesToChannel (int /*midiChannel*/) override { return true; }
};

} // namespace juzi
