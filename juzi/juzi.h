/*******************************************************************************

 BEGIN_JUCE_MODULE_DECLARATION

  ID:               juzi
  vendor:           JuziAudio
  version:          0.3.1
  name:             Juzi Synthesiser
  description:      A simple sine synth with keyboard UI
  dependencies:     juce_audio_utils, juce_dsp

 END_JUCE_MODULE_DECLARATION

*******************************************************************************/

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include "include/Parameters.h"
#include "include/SynthSound.h"
#include "include/SynthVoice.h"
#include "include/JuziLookAndFeel.h"
#include "include/PresetManager.h"
#include "include/PluginProcessor.h"
#include "include/PluginEditor.h"
