# Waveform Oscilloscopes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add real-time `juce::AudioVisualiserComponent` waveform displays — one oscilloscope in the Wave column (oscillator audio output) and one per LFO section (dedicated display oscillators).

**Architecture:** `PluginProcessor` holds `std::atomic<juce::AudioVisualiserComponent*>` for each display and dedicated `Oscillator` display objects for LFOs. In `processBlock`, the final audio buffer is pushed to the oscilloscope visualiser and the display oscillators generate LFO-shaped samples pushed to each LFO visualiser. The `PluginEditor` owns the `AudioVisualiserComponent` instances and registers/deregisters atomic pointers in its constructor/destructor.

**Tech Stack:** JUCE (`juce::AudioVisualiserComponent`, `juce::AudioVisualiserComponent::pushBuffer`), C++17, CMake.

---

## File Map

| File | Change |
|---|---|
| `juzi/include/PluginProcessor.h` | Add atomic visualiser pointers + display `Oscillator` array |
| `juzi/source/PluginProcessor.cpp` | Configure display oscillators + push buffers in `processBlock`, set sample rate in `prepareToPlay` |
| `juzi/include/PluginEditor.h` | Add `AudioVisualiserComponent` members (oscilloscope + lfoVisualisers) |
| `juzi/source/PluginEditor.cpp` | Init, colour, layout, set/clear atomic pointers; grow window to 510px tall |

---

### Task 1: Add visualiser hooks to PluginProcessor

**Files:**
- Modify: `juzi/include/PluginProcessor.h`
- Modify: `juzi/source/PluginProcessor.cpp`

- [ ] **Step 1: Add atomic pointers and display oscillators to PluginProcessor.h**

In `juzi/include/PluginProcessor.h`, add inside the `public:` section (after `parameters`):

```cpp
// Waveform visualiser hooks (set/cleared by PluginEditor)
std::atomic<juce::AudioVisualiserComponent*> oscVisualiser { nullptr };
std::array<std::atomic<juce::AudioVisualiserComponent*>, numLfos> lfoVisualisers {};
```

And in the `private:` section (after `numVoices`):

```cpp
// Dedicated oscillators for LFO waveform display (run on audio thread, no synthesis)
std::array<Oscillator, numLfos> displayOscillators;
```

Also add the required includes at the top — `Oscillator.h` needs to be visible from `PluginProcessor.h`. Add after the existing includes:

```cpp
#include "Oscillator.h"
```

Full updated `PluginProcessor.h`:

```cpp
#pragma once

#include "Parameters.h"
#include "Oscillator.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace juzi
{

class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::MidiKeyboardState keyboardState;
    juce::AudioProcessorValueTreeState apvts;
    Parameters parameters;

    // Waveform visualiser hooks (set/cleared by PluginEditor)
    std::atomic<juce::AudioVisualiserComponent*> oscVisualiser { nullptr };
    std::array<std::atomic<juce::AudioVisualiserComponent*>, numLfos> lfoVisualisers {};

private:
    juce::Synthesiser synthesiser;
    static constexpr int numVoices = 8;

    // Dedicated oscillators for LFO waveform display (run on audio thread, no synthesis)
    std::array<Oscillator, numLfos> displayOscillators;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

} // namespace juzi
```

- [ ] **Step 2: Set display oscillator sample rates in prepareToPlay**

In `juzi/source/PluginProcessor.cpp`, update `prepareToPlay` to call `setSampleRate` on each display oscillator:

```cpp
void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);
    keyboardState.reset();

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i)))
            voice->prepareFilter (sampleRate, samplesPerBlock);
    }

    for (auto& osc : displayOscillators)
        osc.setSampleRate (sampleRate);
}
```

- [ ] **Step 3: Push audio and LFO display buffers in processBlock**

In `PluginProcessor::processBlock`, after `synthesiser.renderNextBlock`, add:

```cpp
    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());

    // --- Oscilloscope push ---
    if (auto* vis = oscVisualiser.load())
        vis->pushBuffer (buffer);

    // --- LFO display push ---
    juce::AudioBuffer<float> lfoDisplayBuf (1, buffer.getNumSamples());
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

            vis->pushBuffer (lfoDisplayBuf);
        }
    }
```

- [ ] **Step 4: Build and verify it compiles**

```bash
cd /Users/uzi.halaby.senerman/dev/Audio/juzi
cmake --build --preset default 2>&1 | tail -20
```

Expected: build succeeds (0 errors).

- [ ] **Step 5: Commit**

```bash
git add juzi/include/PluginProcessor.h juzi/source/PluginProcessor.cpp
git commit -m "feat: add visualiser hooks and display oscillators to PluginProcessor

Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>"
```

---

### Task 2: Add AudioVisualiserComponent members to PluginEditor

**Files:**
- Modify: `juzi/include/PluginEditor.h`

- [ ] **Step 1: Declare AudioVisualiserComponent members in PluginEditor.h**

Add to the `private:` section of `PluginEditor`, after the `lfoControls` block:

```cpp
// Waveform displays
juce::AudioVisualiserComponent oscVisualiser { 1 };
std::array<juce::AudioVisualiserComponent, numLfos> lfoVisualisers { { { 1 }, { 1 } } };
```

- [ ] **Step 2: Build and verify it compiles**

```bash
cd /Users/uzi.halaby.senerman/dev/Audio/juzi
cmake --build --preset default 2>&1 | tail -20
```

Expected: build succeeds.

---

### Task 3: Initialise, style, and register visualisers in PluginEditor

**Files:**
- Modify: `juzi/source/PluginEditor.cpp`

- [ ] **Step 1: Configure and register oscilloscope in PluginEditor constructor**

In `PluginEditor::PluginEditor`, before `keyboardComponent.setAvailableRange(...)`, add:

```cpp
    // --- Oscilloscope ---
    oscVisualiser.setColours (JuziLookAndFeel::bgPanel, JuziLookAndFeel::accentBright);
    oscVisualiser.setBufferSize (512);
    addAndMakeVisible (oscVisualiser);
    processorRef.oscVisualiser.store (&oscVisualiser);

    // --- LFO visualisers ---
    for (size_t l = 0; l < numLfos; ++l)
    {
        lfoVisualisers[l].setColours (JuziLookAndFeel::bgPanel, JuziLookAndFeel::highlight);
        lfoVisualisers[l].setBufferSize (512);
        addAndMakeVisible (lfoVisualisers[l]);
        processorRef.lfoVisualisers[l].store (&lfoVisualisers[l]);
    }
```

- [ ] **Step 2: Clear atomic pointers in PluginEditor destructor**

In `PluginEditor::~PluginEditor()`, before `setLookAndFeel(nullptr)`:

```cpp
PluginEditor::~PluginEditor()
{
    processorRef.oscVisualiser.store (nullptr);
    for (size_t l = 0; l < numLfos; ++l)
        processorRef.lfoVisualisers[l].store (nullptr);

    setLookAndFeel (nullptr);
}
```

- [ ] **Step 3: Build and verify it compiles**

```bash
cd /Users/uzi.halaby.senerman/dev/Audio/juzi
cmake --build --preset default 2>&1 | tail -20
```

Expected: build succeeds.

- [ ] **Step 4: Commit**

```bash
git add juzi/include/PluginEditor.h juzi/source/PluginEditor.cpp
git commit -m "feat: add AudioVisualiserComponent members and register with processor

Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>"
```

---

### Task 4: Layout — place visualisers in resized() and grow window

**Files:**
- Modify: `juzi/source/PluginEditor.cpp`

- [ ] **Step 1: Grow the window height from 420 to 510**

Change `setSize (900, 420)` at the end of the constructor to:

```cpp
    setSize (900, 510);
```

- [ ] **Step 2: Add oscilloscope bounds in resized() — Column 1**

In `resized()`, inside the "Column 1: Wave Shape" block, after `waveShapeLabel.setBounds(...)` and its gap, place the oscilloscope before the buttons:

```cpp
    // --- Column 1: Wave Shape ---
    auto waveCol = leftInner.removeFromLeft (col1W).reduced (4);
    waveShapeLabel.setBounds (waveCol.removeFromTop (28));
    waveCol.removeFromTop (4);
    oscVisualiser.setBounds (waveCol.removeFromTop (55));   // <-- NEW
    waveCol.removeFromTop (4);
    for (auto& button : waveShapeButtons)
        button.setBounds (waveCol.removeFromTop (24));
```

- [ ] **Step 3: Add LFO visualiser bounds in resized() — Column 4**

In the LFO layout loop, after placing the title label (and its gap), place the LFO visualiser before the rate/depth label row:

```cpp
    for (size_t l = 0; l < numLfos; ++l)
    {
        if (l > 0)
            lfoCol.removeFromTop (12);

        auto& ctrl = lfoControls[l];
        if (l > 0)
        {
            ctrl.titleLabel.setBounds (lfoCol.removeFromTop (titleH));
        }

        lfoVisualisers[l].setBounds (lfoCol.removeFromTop (45));  // <-- NEW
        lfoCol.removeFromTop (4);                                  // <-- NEW

        // Labels: Rate | Depth
        auto labelRow = lfoCol.removeFromTop (labelH);
        ctrl.rateLabel.setBounds (labelRow.removeFromLeft (knobColWidth));
        ctrl.depthLabel.setBounds (labelRow.removeFromLeft (knobColWidth));
        ctrl.shapeLabel.setBounds (labelRow);

        // Controls: Rate knob | Depth knob | Shape buttons
        auto shapeButtonH = static_cast<int> (waveShapeNames.size()) * 20;
        auto controlH = juce::jmax (sliderH, shapeButtonH);
        auto controlRow = lfoCol.removeFromTop (controlH);
        ctrl.rateSlider.setBounds (controlRow.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.depthSlider.setBounds (controlRow.removeFromLeft (knobColWidth).reduced (2, 0));
        auto shapeCol = controlRow;
        for (auto& button : ctrl.shapeButtons)
            button.setBounds (shapeCol.removeFromTop (20));
    }
```

- [ ] **Step 4: Build and run standalone**

```bash
cd /Users/uzi.halaby.senerman/dev/Audio/juzi
cmake --build --preset default 2>&1 | tail -20
open build/default/juzi_artefacts/Standalone/juzi.app
```

Expected: plugin window is 900×510; oscilloscope appears in the Wave column; two LFO displays appear in the LFO column. Playing notes shows the audio waveform; the LFO displays animate continuously.

- [ ] **Step 5: Commit**

```bash
git add juzi/source/PluginEditor.cpp
git commit -m "feat: layout waveform oscilloscopes in Wave and LFO columns

Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>"
```
