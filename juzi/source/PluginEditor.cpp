#include "../include/PluginEditor.h"
#include "../include/PluginProcessor.h"
#include <Version.h>
#include <cmath>

namespace juzi
{
namespace
{
void setDoubleClickDefault (juce::Slider& slider, juce::AudioProcessor& processor, const juce::String& parameterId)
{
    auto& parameter = Parameters::getParameter (processor, parameterId);
    slider.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue ()));
}
} // namespace

juce::AudioProcessorEditor* PluginProcessor::createEditor ()
{
    return std::make_unique<PluginEditor> (*this).release ();
}

class ControlsPanel final : public juce::Component
{
public:
    explicit ControlsPanel (PluginEditor& editorIn) : editor (editorIn) { setName ("Synth Controls"); }

    void addControls ();
    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    PluginEditor& editor;
    int outputVolumeDividerY = 0;
};

class ModMatrixPanel final : public juce::Component
{
public:
    explicit ModMatrixPanel (PluginEditor& editorIn) : editor (editorIn) { setName ("Mod Matrix"); }

    void addControls ();
    void paint (juce::Graphics& g) override;
    void resized () override;

private:
    PluginEditor& editor;
};

void ControlsPanel::addControls ()
{
    addAndMakeVisible (editor.versionLabel);
    addAndMakeVisible (editor.presetCombo);
    addAndMakeVisible (editor.prevPresetButton);
    addAndMakeVisible (editor.nextPresetButton);
    addAndMakeVisible (editor.savePresetButton);
    addAndMakeVisible (editor.keyboardComponent);
    addAndMakeVisible (editor.oscVisualiser);

    for (auto& osc : editor.oscControls)
    {
        for (auto& button : osc.shapeButtons)
            addAndMakeVisible (button);
        addAndMakeVisible (osc.shapeLabel);
        addAndMakeVisible (osc.levelSlider);
        addAndMakeVisible (osc.levelLabel);
    }

    addAndMakeVisible (editor.noiseLabel);
    addAndMakeVisible (editor.noiseLevelSlider);
    addAndMakeVisible (editor.noiseLevelLabel);
    addAndMakeVisible (editor.outputVolumeKnob);
    addAndMakeVisible (editor.outputVolumeLabel);
    for (auto& button : editor.filterTypeButtons)
        addAndMakeVisible (button);
    addAndMakeVisible (editor.filterTypeLabel);
    addAndMakeVisible (editor.cutoffSlider);
    addAndMakeVisible (editor.cutoffLabel);

    for (auto& adsr : editor.adsrControls)
    {
        addAndMakeVisible (adsr.titleLabel);
        addAndMakeVisible (adsr.attackSlider);
        addAndMakeVisible (adsr.decaySlider);
        addAndMakeVisible (adsr.sustainSlider);
        addAndMakeVisible (adsr.releaseSlider);
        addAndMakeVisible (adsr.attackLabel);
        addAndMakeVisible (adsr.decayLabel);
        addAndMakeVisible (adsr.sustainLabel);
        addAndMakeVisible (adsr.releaseLabel);
        addAndMakeVisible (adsr.display);
    }

    for (auto& lfo : editor.lfoControls)
    {
        addAndMakeVisible (lfo.titleLabel);
        addAndMakeVisible (lfo.rateSlider);
        addAndMakeVisible (lfo.depthSlider);
        addAndMakeVisible (lfo.rateLabel);
        addAndMakeVisible (lfo.depthLabel);
        addAndMakeVisible (lfo.shapeLabel);
        for (auto& button : lfo.shapeButtons)
            addAndMakeVisible (button);
        addAndMakeVisible (lfo.visualiser);
    }
}

void ModMatrixPanel::addControls ()
{
    addAndMakeVisible (editor.modMatrixLabel);
    for (auto& header : editor.modDestHeaders)
        addAndMakeVisible (header);
    for (auto& label : editor.modSourceRowLabels)
        addAndMakeVisible (label);
    for (auto& row : editor.modSliders)
        for (auto& slider : row)
            addAndMakeVisible (slider);
    for (auto& helper : editor.manualTestHelpers)
        addAndMakeVisible (helper.button);
    addAndMakeVisible (editor.manualTestRateLabel);
    addAndMakeVisible (editor.manualTestRateSlider);
}

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (p), processorRef (p),
      keyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);

    controlsPanel = std::make_unique<ControlsPanel> (*this);
    modMatrixPanel = std::make_unique<ModMatrixPanel> (*this);
    addAndMakeVisible (*controlsPanel);
    controlsPanel->addAndMakeVisible (*modMatrixPanel);

    versionLabel.setText (juce::String ("juzi ") + versionString + " (" + juce::String (buildNumber) + ")",
                          juce::dontSendNotification);
    versionLabel.setFont (juce::FontOptions (14.0f));
    versionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (versionLabel);

    // Preset bar
    presetCombo.setTextWhenNothingSelected ("(no preset)");
    presetCombo.onChange = [this]
    {
        auto id = presetCombo.getSelectedId ();
        if (id <= 0)
            return;
        auto idx = id - 1;
        if (idx != processorRef.presetManager.getCurrentIndex ())
            processorRef.presetManager.loadPreset (idx);
    };
    addAndMakeVisible (presetCombo);

    prevPresetButton.onClick = [this] { processorRef.presetManager.loadPrevious (); };
    nextPresetButton.onClick = [this] { processorRef.presetManager.loadNext (); };
    savePresetButton.onClick = [this] { promptSavePreset (); };
    addAndMakeVisible (prevPresetButton);
    addAndMakeVisible (nextPresetButton);
    addAndMakeVisible (savePresetButton);

    processorRef.presetManager.addChangeListener (this);
    refreshPresetCombo ();

    // Oscillator shape buttons and level sliders
    for (size_t o = 0; o < numOscs; ++o)
    {
        auto& osc = oscControls[o];
        const auto name = "OSC " + juce::String (o + 1);
        const auto shapeId = Parameters::oscShapeId (static_cast<int> (o));
        const auto levelId = Parameters::oscLevelId (static_cast<int> (o));
        const auto groupId = oscShapeRadioGroupBase + static_cast<int> (o);

        for (size_t i = 0; i < osc.shapeButtons.size (); ++i)
        {
            osc.shapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
            osc.shapeButtons[i].setRadioGroupId (groupId);
            osc.shapeButtons[i].onClick = [this, o, i]
            {
                oscControls[o].shapeButtons[i].setToggleState (true, juce::dontSendNotification);
                oscControls[o].shapeAttachment->setValueAsCompleteGesture (static_cast<float> (i));
            };
            addAndMakeVisible (osc.shapeButtons[i]);
        }

        osc.shapeLabel.setText (name, juce::dontSendNotification);
        osc.shapeLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        osc.shapeLabel.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (osc.shapeLabel);

        osc.shapeAttachment = std::make_unique<juce::ParameterAttachment> (
            Parameters::getParameter (p, shapeId),
            [this, o] (float newValue)
            {
                auto index = static_cast<int> (std::round (newValue));
                for (size_t i = 0; i < oscControls[o].shapeButtons.size (); ++i)
                    oscControls[o].shapeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                                   juce::dontSendNotification);
            },
            nullptr);
        osc.shapeAttachment->sendInitialUpdate ();

        osc.levelSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        osc.levelSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 35, 14);
        setDoubleClickDefault (osc.levelSlider, p, levelId);
        addAndMakeVisible (osc.levelSlider);
        osc.levelLabel.setText (name, juce::dontSendNotification);
        osc.levelLabel.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (osc.levelLabel);
        osc.levelAttachment =
            std::make_unique<SliderAttachment> (Parameters::getParameter (p, levelId), osc.levelSlider);
    }

    // Noise
    noiseLabel.setText ("MIXER", juce::dontSendNotification);
    noiseLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    noiseLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (noiseLabel);

    noiseLevelSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    noiseLevelSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 35, 14);
    setDoubleClickDefault (noiseLevelSlider, p, Parameters::noiseLevelId);
    addAndMakeVisible (noiseLevelSlider);
    noiseLevelLabel.setText ("Noise", juce::dontSendNotification);
    noiseLevelLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (noiseLevelLabel);
    noiseLevelAttachment =
        std::make_unique<SliderAttachment> (Parameters::getParameter (p, Parameters::noiseLevelId), noiseLevelSlider);

    outputVolumeKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    outputVolumeKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 14);
    setDoubleClickDefault (outputVolumeKnob, p, Parameters::outputVolumeId);
    addAndMakeVisible (outputVolumeKnob);
    outputVolumeLabel.setText ("Volume", juce::dontSendNotification);
    outputVolumeLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    outputVolumeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (outputVolumeLabel);
    outputVolumeAttachment =
        std::make_unique<SliderAttachment> (Parameters::getParameter (p, Parameters::outputVolumeId), outputVolumeKnob);

    // Filter type radio buttons
    for (size_t i = 0; i < filterTypeButtons.size (); ++i)
    {
        filterTypeButtons[i].setButtonText (filterTypeNames[static_cast<int> (i)]);
        filterTypeButtons[i].setRadioGroupId (filterTypeRadioGroupId);
        filterTypeButtons[i].onClick = [this, i]
        {
            filterTypeButtons[i].setToggleState (true, juce::dontSendNotification);
            filterTypeParamAttachment->setValueAsCompleteGesture (static_cast<float> (i));
        };
        addAndMakeVisible (filterTypeButtons[i]);
    }

    filterTypeLabel.setText ("FILTER", juce::dontSendNotification);
    filterTypeLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    filterTypeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (filterTypeLabel);

    filterTypeParamAttachment = std::make_unique<juce::ParameterAttachment> (
        Parameters::getParameter (p, Parameters::filterTypeId),
        [this] (float newValue)
        {
            auto index = static_cast<int> (std::round (newValue));
            for (size_t i = 0; i < filterTypeButtons.size (); ++i)
                filterTypeButtons[i].setToggleState (static_cast<int> (i) == index, juce::dontSendNotification);
        },
        nullptr);
    filterTypeParamAttachment->sendInitialUpdate ();

    // Cutoff knob
    cutoffSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    cutoffSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    cutoffSlider.setTextValueSuffix (" Hz");
    setDoubleClickDefault (cutoffSlider, p, Parameters::cutoffId);
    addAndMakeVisible (cutoffSlider);

    cutoffLabel.setText ("Cutoff", juce::dontSendNotification);
    cutoffLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (cutoffLabel);

    cutoffAttachment =
        std::make_unique<SliderAttachment> (Parameters::getParameter (p, Parameters::cutoffId), cutoffSlider);

    // ADSR sliders
    for (size_t e = 0; e < numAdsrs; ++e)
    {
        auto& ctrl = adsrControls[e];
        ctrl.titleLabel.setText ("ADSR " + juce::String (e + 1), juce::dontSendNotification);
        ctrl.titleLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        ctrl.titleLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (ctrl.titleLabel);

        setupSlider (ctrl.attackSlider, ctrl.attackLabel, "Attack", p, Parameters::attackId (static_cast<int> (e)),
                     ctrl.attackAttachment);
        setupSlider (ctrl.decaySlider, ctrl.decayLabel, "Decay", p, Parameters::decayId (static_cast<int> (e)),
                     ctrl.decayAttachment);
        setupSlider (ctrl.sustainSlider, ctrl.sustainLabel, "Sustain", p, Parameters::sustainId (static_cast<int> (e)),
                     ctrl.sustainAttachment);
        setupSlider (ctrl.releaseSlider, ctrl.releaseLabel, "Release", p, Parameters::releaseId (static_cast<int> (e)),
                     ctrl.releaseAttachment);

        ctrl.attackSlider.onValueChange = [this, e] { updateAdsrDisplay (e); };
        ctrl.decaySlider.onValueChange = [this, e] { updateAdsrDisplay (e); };
        ctrl.sustainSlider.onValueChange = [this, e] { updateAdsrDisplay (e); };
        ctrl.releaseSlider.onValueChange = [this, e] { updateAdsrDisplay (e); };
        addAndMakeVisible (ctrl.display);
        updateAdsrDisplay (e);
    }

    // LFO sliders
    for (size_t l = 0; l < numLfos; ++l)
    {
        auto& ctrl = lfoControls[l];
        ctrl.titleLabel.setText ("LFO " + juce::String (l + 1), juce::dontSendNotification);
        ctrl.titleLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        ctrl.titleLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (ctrl.titleLabel);

        setupSlider (ctrl.rateSlider, ctrl.rateLabel, "Rate", p, Parameters::lfoRateId (static_cast<int> (l)),
                     ctrl.rateAttachment);
        ctrl.rateSlider.setTextValueSuffix (" Hz");
        setupSlider (ctrl.depthSlider, ctrl.depthLabel, "Depth", p, Parameters::lfoDepthId (static_cast<int> (l)),
                     ctrl.depthAttachment);

        ctrl.shapeLabel.setText ("Shape", juce::dontSendNotification);
        ctrl.shapeLabel.setFont (juce::FontOptions (12.0f));
        ctrl.shapeLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (ctrl.shapeLabel);

        for (size_t i = 0; i < ctrl.shapeButtons.size (); ++i)
        {
            ctrl.shapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
            ctrl.shapeButtons[i].setRadioGroupId (lfoShapeRadioGroupId + static_cast<int> (l));
            ctrl.shapeButtons[i].onClick = [this, l, i]
            {
                lfoControls[l].shapeButtons[i].setToggleState (true, juce::dontSendNotification);
                lfoControls[l].shapeParamAttachment->setValueAsCompleteGesture (static_cast<float> (i));
            };
            addAndMakeVisible (ctrl.shapeButtons[i]);
        }

        ctrl.shapeParamAttachment = std::make_unique<juce::ParameterAttachment> (
            Parameters::getParameter (p, Parameters::lfoShapeId (static_cast<int> (l))),
            [this, l] (float newValue)
            {
                auto index = static_cast<int> (std::round (newValue));
                for (size_t i = 0; i < lfoControls[l].shapeButtons.size (); ++i)
                    lfoControls[l].shapeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                                   juce::dontSendNotification);
            },
            nullptr);
        ctrl.shapeParamAttachment->sendInitialUpdate ();
    }

    // Mod matrix strip
    modMatrixLabel.setText ("MOD MATRIX", juce::dontSendNotification);
    modMatrixLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    modMatrixLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (modMatrixLabel);

    for (size_t d = 0; d < numModDests; ++d)
    {
        modDestHeaders[d].setText (modDestNames[static_cast<int> (d)], juce::dontSendNotification);
        modDestHeaders[d].setFont (juce::FontOptions (12.0f, juce::Font::bold));
        modDestHeaders[d].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (modDestHeaders[d]);
    }

    for (size_t e = 0; e < numModSources; ++e)
    {
        modSourceRowLabels[e].setText (modSourceNames[static_cast<int> (e)], juce::dontSendNotification);
        modSourceRowLabels[e].setFont (juce::FontOptions (12.0f));
        modSourceRowLabels[e].setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (modSourceRowLabels[e]);

        for (size_t d = 0; d < numModDests; ++d)
        {
            modSliders[e][d].setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            modSliders[e][d].setTextBoxStyle (juce::Slider::TextBoxBelow, false, 40, 14);
            setDoubleClickDefault (modSliders[e][d], p, Parameters::modId (static_cast<int> (e), static_cast<int> (d)));
            modSliders[e][d].textFromValueFunction = [] (double v)
            { return juce::String (std::fpclassify (v) == FP_ZERO ? 0.0 : v, 2); };
            addAndMakeVisible (modSliders[e][d]);

            modAttachments[e][d] = std::make_unique<SliderAttachment> (
                Parameters::getParameter (p, Parameters::modId (static_cast<int> (e), static_cast<int> (d))),
                modSliders[e][d]);
        }
    }

    manualTestRateSlider.setName ("Helper Rate");
    manualTestRateSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    manualTestRateSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 100, 14);
    manualTestRateSlider.setRange (0.5, 10.0);
    manualTestRateSlider.setNumDecimalPlacesToDisplay (2);
    manualTestRateSlider.setTextValueSuffix (" steps/s");
    manualTestRateSlider.setValue (1000.0 / 350.0, juce::dontSendNotification);
    manualTestRateSlider.setDoubleClickReturnValue (true, 1000.0 / 350.0);
    manualTestRateLabel.setText ("Helper Rate", juce::dontSendNotification);
    manualTestRateLabel.setJustificationType (juce::Justification::centred);

    for (size_t i = 0; i < manualTestHelpers.size (); ++i)
    {
        auto& helper = manualTestHelpers[i];
        helper.button.setButtonText ("Manual Tests Helper " + juce::String (i + 1));
        helper.button.setClickingTogglesState (true);
        helper.button.setColour (juce::TextButton::buttonOnColourId, JuziLookAndFeel::accent);
        helper.button.setColour (juce::TextButton::textColourOnId, JuziLookAndFeel::bgDark);
        helper.button.onClick = [this, i]
        {
            auto& activeHelper = manualTestHelpers[i];
            if (activeHelper.button.getToggleState ())
            {
                for (auto& otherHelper : manualTestHelpers)
                {
                    if (&otherHelper == &activeHelper)
                        continue;

                    otherHelper.button.setToggleState (false, juce::dontSendNotification);
                    stopManualTestHelper (otherHelper);
                    otherHelper.step = 0;
                    otherHelper.nextStepTimeMs = 0.0;
                }
                activeHelper.step = 0;
                activeHelper.nextStepTimeMs = 0.0;
            }
            else
            {
                stopManualTestHelper (activeHelper);
                activeHelper.step = 0;
                activeHelper.nextStepTimeMs = 0.0;
            }
        };
    }

    // --- Oscilloscope (triggered live display) ---
    addAndMakeVisible (oscVisualiser);

    // --- LFO visualisers ---
    for (size_t l = 0; l < numLfos; ++l)
    {
        auto& vis = lfoControls[l].visualiser;
        vis.setColours (JuziLookAndFeel::bgPanel, JuziLookAndFeel::highlight);
        vis.setBufferSize (512);
        addAndMakeVisible (vis);
    }

    keyboardComponent.setAvailableRange (21, 108);
    addAndMakeVisible (keyboardComponent);
    controlsPanel->addControls ();
    modMatrixPanel->addControls ();
    oscVisualiser.setName ("Oscilloscope");
    setSize (900, 760);
    startTimerHz (30);
}

PluginEditor::~PluginEditor ()
{
    stopTimer ();
    for (auto& helper : manualTestHelpers)
        stopManualTestHelper (helper);
    processorRef.presetManager.removeChangeListener (this);

    setLookAndFeel (nullptr);
}

void PluginEditor::timerCallback ()
{
    updateManualTestHelpers (juce::Time::getMillisecondCounterHiRes ());

    std::array<float, VisualisationBuffer::capacity> samples;
    const auto count = processorRef.oscDisplaySamples.popSamples (samples.data (), static_cast<int> (samples.size ()));
    if (count > 0)
        oscVisualiser.pushSamples (samples.data (), count);

    for (size_t l = 0; l < numLfos; ++l)
    {
        const auto lfoCount =
            processorRef.lfoDisplaySamples[l].popSamples (samples.data (), static_cast<int> (samples.size ()));
        if (lfoCount > 0)
        {
            const float* channels[] = {samples.data ()};
            lfoControls[l].visualiser.pushBuffer (channels, 1, lfoCount);
        }
    }
}

void PluginEditor::updateManualTestHelpers (double nowMs)
{
    constexpr std::array<std::array<std::array<int, 4>, 4>, 2> phrases{{
        {{{60, 0, 0, 0}, {62, 0, 0, 0}, {64, 0, 0, 0}, {67, 0, 0, 0}}},
        {{{48, 52, 55, 72}, {43, 50, 55, 74}, {45, 52, 57, 76}, {43, 50, 55, 79}}},
    }};

    for (size_t helperIndex = 0; helperIndex < manualTestHelpers.size (); ++helperIndex)
    {
        auto& helper = manualTestHelpers[helperIndex];
        if (!helper.button.getToggleState () || helper.nextStepTimeMs > nowMs)
            continue;

        stopManualTestHelper (helper);

        const auto& notes = phrases[helperIndex][helper.step];
        helper.activeNoteCount = helperIndex == 0 ? 1 : notes.size ();
        for (size_t i = 0; i < helper.activeNoteCount; ++i)
        {
            helper.activeNotes[i] = notes[i];
            processorRef.keyboardState.noteOn (1, notes[i], 0.8f);
        }

        helper.step = (helper.step + 1) % phrases[helperIndex].size ();
        helper.nextStepTimeMs = nowMs + 1000.0 / manualTestRateSlider.getValue ();
    }
}

void PluginEditor::stopManualTestHelper (ManualTestHelper& helper)
{
    for (size_t i = 0; i < helper.activeNoteCount; ++i)
        processorRef.keyboardState.noteOff (1, helper.activeNotes[i], 0.0f);

    helper.activeNoteCount = 0;
}

void PluginEditor::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &processorRef.presetManager)
        refreshPresetCombo ();
}

void PluginEditor::refreshPresetCombo ()
{
    auto& pm = processorRef.presetManager;
    presetCombo.clear (juce::dontSendNotification);

    const auto names = pm.getPresetNames ();
    const auto numInternal = pm.getNumInternalPresets ();

    for (int i = 0; i < names.size (); ++i)
    {
        if (i == numInternal && numInternal > 0)
            presetCombo.addSeparator ();
        presetCombo.addItem (names[i], i + 1);
    }

    auto idx = pm.getCurrentIndex ();
    if (idx >= 0)
        presetCombo.setSelectedId (idx + 1, juce::dontSendNotification);

    prevPresetButton.setEnabled (idx > 0);
    nextPresetButton.setEnabled (idx + 1 < names.size ());
}

void PluginEditor::promptSavePreset ()
{
    auto& pm = processorRef.presetManager;
    const auto names = pm.getPresetNames ();
    auto initialName = pm.getCurrentIndex () >= 0 ? names[pm.getCurrentIndex ()] : juce::String ();

    auto dialog = std::make_unique<juce::AlertWindow> (
        "Save Preset", "Enter a name for the preset:", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", initialName);
    dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    auto* dialogPtr = dialog.get ();
    dialogPtr->enterModalState (true,
                                juce::ModalCallbackFunction::create (
                                    [this, owned = std::move (dialog)] (int result) mutable
                                    {
                                        if (result == 1)
                                            processorRef.presetManager.savePreset (
                                                owned->getTextEditorContents ("name"));
                                    }),
                                false);
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (JuziLookAndFeel::bgDark);
}

void PluginEditor::resized ()
{
    controlsPanel->setBounds (getLocalBounds ());
}

void ControlsPanel::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds ().reduced (4);
    bounds.removeFromTop (26);
    bounds.removeFromBottom (82); // keyboard

    // Split: left panel and right mod matrix
    bounds.removeFromRight (170);
    auto leftPanel = bounds;

    // Left panel border
    g.setColour (JuziLookAndFeel::divider);
    g.drawRoundedRectangle (leftPanel.toFloat (), 6.0f, 1.5f);

    // Vertical dividers inside left panel
    auto inner = leftPanel.reduced (2);
    auto colSrcW = 160;
    auto col2W = 120;
    auto remainW = inner.getWidth () - colSrcW - col2W;
    auto col3W = remainW * 11 / 20;
    auto colSrcX = inner.getX () + colSrcW;
    auto col2X = colSrcX + col2W;
    auto col3X = col2X + col3W;

    g.setColour (JuziLookAndFeel::divider);
    // Inner divider between OSC1 and OSC2 (half-width, top portion only)
    auto oscAreaH = 18 + 2 + 4 * 20 + 4; // approximate height of OSC buttons area
    g.drawVerticalLine (inner.getX () + colSrcW / 2, static_cast<float> (inner.getY ()),
                        static_cast<float> (inner.getY () + oscAreaH));
    // Main column dividers
    g.drawVerticalLine (colSrcX, static_cast<float> (inner.getY ()), static_cast<float> (inner.getBottom ()));
    g.drawVerticalLine (col2X, static_cast<float> (inner.getY ()), static_cast<float> (inner.getBottom ()));
    g.drawVerticalLine (col3X, static_cast<float> (inner.getY ()), static_cast<float> (inner.getBottom ()));

    // Horizontal divider between OSC section and Mixer within the source column
    g.drawHorizontalLine (inner.getY () + oscAreaH + 40, static_cast<float> (inner.getX () + 4),
                          static_cast<float> (colSrcX - 4));

    // Horizontal divider above output volume label
    if (outputVolumeDividerY > 0)
        g.drawHorizontalLine (outputVolumeDividerY, static_cast<float> (inner.getX () + 4),
                              static_cast<float> (colSrcX - 4));

    // Horizontal dividers between ADSRs
    // Actual ADSR1 content: titleLabel(28) + gap(4) + display(50) + gap(3) + labels(14) + knobs(knobColW+14)
    auto adsrArea = inner.withLeft (col2X).withRight (col3X).reduced (4);
    auto knobColW = adsrArea.getWidth () / 4;
    auto adsrGap = 12;
    auto adsr1H = 28 + 4 + 50 + 3 + 14 + (knobColW + 14); // full first section height

    for (size_t d = 1; d < numAdsrs; ++d)
    {
        auto divY =
            adsrArea.getY () + static_cast<int> (d) * adsr1H + (static_cast<int> (d) - 1) * adsrGap + adsrGap / 2;
        g.drawHorizontalLine (divY, static_cast<float> (col2X + 4), static_cast<float> (col3X - 4));
    }

    // Horizontal dividers between LFOs
    // Actual LFO1 content: titleLabel(28) + gap(4) + visualiser(45) + gap(4) + labels(14) + controls
    auto lfoArea = inner.withLeft (col3X).reduced (4);
    auto lfoShapeH = static_cast<int> (waveShapeNames.size ()) * 20;
    auto lfoCtrlH = juce::jmax (knobColW + 14, lfoShapeH);
    auto lfo1H = 28 + 4 + 45 + 4 + 14 + lfoCtrlH;

    for (size_t d = 1; d < numLfos; ++d)
    {
        auto divY = lfoArea.getY () + static_cast<int> (d) * lfo1H + (static_cast<int> (d) - 1) * adsrGap + adsrGap / 2;
        g.drawHorizontalLine (divY, static_cast<float> (col3X + 4), static_cast<float> (inner.getRight () - 4));
    }

    // Section header underlines
    auto headerY = static_cast<float> (inner.getY () + 28);
    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (colSrcX + 4), static_cast<float> (col2X - 4));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (col2X + 4), static_cast<float> (col3X - 4));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (col3X + 4),
                          static_cast<float> (inner.getRight () - 4));
}

void ModMatrixPanel::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds ().toFloat ();
    g.setColour (JuziLookAndFeel::divider);
    g.drawRoundedRectangle (bounds.withLeft (bounds.getX () + 4.0f), 6.0f, 1.5f);

    auto inner = getLocalBounds ().reduced (6);
    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (30, static_cast<float> (inner.getX () + 4), static_cast<float> (inner.getRight () - 4));
}

void ControlsPanel::resized ()
{
    auto& versionLabel = editor.versionLabel;
    auto& prevPresetButton = editor.prevPresetButton;
    auto& nextPresetButton = editor.nextPresetButton;
    auto& savePresetButton = editor.savePresetButton;
    auto& presetCombo = editor.presetCombo;
    auto& keyboardComponent = editor.keyboardComponent;
    auto& oscVisualiser = editor.oscVisualiser;
    auto& oscControls = editor.oscControls;
    auto& noiseLabel = editor.noiseLabel;
    auto& noiseLevelSlider = editor.noiseLevelSlider;
    auto& noiseLevelLabel = editor.noiseLevelLabel;
    auto& outputVolumeKnob = editor.outputVolumeKnob;
    auto& outputVolumeLabel = editor.outputVolumeLabel;
    auto& filterTypeButtons = editor.filterTypeButtons;
    auto& filterTypeLabel = editor.filterTypeLabel;
    auto& cutoffSlider = editor.cutoffSlider;
    auto& cutoffLabel = editor.cutoffLabel;
    auto& adsrControls = editor.adsrControls;
    auto& lfoControls = editor.lfoControls;
    auto& modMatrixPanel = editor.modMatrixPanel;

    auto area = getLocalBounds ();

    auto topBar = area.removeFromTop (28);
    versionLabel.setBounds (topBar.removeFromLeft (140));

    topBar.reduce (4, 2);
    savePresetButton.setBounds (topBar.removeFromRight (60));
    topBar.removeFromRight (6);
    nextPresetButton.setBounds (topBar.removeFromRight (28));
    topBar.removeFromRight (2);
    prevPresetButton.setBounds (topBar.removeFromLeft (28));
    topBar.removeFromLeft (2);
    presetCombo.setBounds (topBar);

    // Keyboard at bottom, centred
    auto keyboardArea = area.removeFromBottom (80);
    keyboardComponent.setBounds (
        keyboardArea.withSizeKeepingCentre (keyboardArea.getWidth (), keyboardArea.getHeight ()));

    // Keep the oscilloscope clear of the manual helper controls.
    auto oscilloscopeArea = area.removeFromBottom (275).reduced (4, 2);
    oscilloscopeArea.removeFromRight (170);
    oscVisualiser.setBounds (oscilloscopeArea);

    // Split remaining area: left for synth params, right fixed-width for mod matrix
    auto panelArea = area.reduced (4, 2);
    panelArea.removeFromRight (170);
    auto leftPanel = panelArea.withRight (panelArea.getRight () - 4);

    // Left panel columns: OSC1+OSC2+Mixer (combined 160px), Filter, ADSRs, LFOs
    auto leftInner = leftPanel.reduced (4);
    auto colSrcW = 160; // OSC1 | OSC2 side by side, Mixer below
    auto col2W = 120;   // Filter
    auto remainW = leftInner.getWidth () - colSrcW - col2W;
    auto col3W = remainW * 11 / 20; // ADSRs get slightly more

    // --- Combined OSC + Mixer column ---
    auto srcArea = leftInner.removeFromLeft (colSrcW).reduced (4);
    auto oscAreaH = 18 + 2 + 4 * 20; // header + gap + 4 buttons = 100px
    auto oscRow = srcArea.removeFromTop (oscAreaH);

    // OSC 1 (left half)
    {
        auto osc1Col = oscRow.removeFromLeft (oscRow.getWidth () / 2);
        oscControls[0].shapeLabel.setBounds (osc1Col.removeFromTop (18));
        osc1Col.removeFromTop (2);
        for (auto& btn : oscControls[0].shapeButtons)
            btn.setBounds (osc1Col.removeFromTop (20));
    }

    // OSC 2 (right half)
    {
        oscControls[1].shapeLabel.setBounds (oscRow.removeFromTop (18));
        oscRow.removeFromTop (2);
        for (auto& btn : oscControls[1].shapeButtons)
            btn.setBounds (oscRow.removeFromTop (20));
    }

    // Mixer below, spanning full column width
    srcArea.removeFromTop (48);
    noiseLabel.setBounds (srcArea.removeFromTop (18));
    srcArea.removeFromTop (4);
    auto mixLabelW = 38;
    for (auto [label, slider] :
         {std::pair<juce::Label*, juce::Slider*>{&oscControls[0].levelLabel, &oscControls[0].levelSlider},
          {&oscControls[1].levelLabel, &oscControls[1].levelSlider},
          {&noiseLevelLabel, &noiseLevelSlider}})
    {
        auto row = srcArea.removeFromTop (20);
        label->setBounds (row.removeFromLeft (mixLabelW));
        slider->setBounds (row);
        srcArea.removeFromTop (4);
    }

    // Output volume knob centred below mixer
    srcArea.removeFromTop (8);
    outputVolumeDividerY = srcArea.getY ();
    srcArea.removeFromTop (10);
    outputVolumeLabel.setBounds (srcArea.removeFromTop (16));
    srcArea.removeFromTop (4);
    auto outKnobSize = juce::jmin (90, srcArea.getHeight ());
    auto knobArea = srcArea.removeFromTop (outKnobSize);
    outputVolumeKnob.setBounds (knobArea.withSizeKeepingCentre (outKnobSize, outKnobSize));
    auto filterCol = leftInner.removeFromLeft (col2W).reduced (4);
    filterTypeLabel.setBounds (filterCol.removeFromTop (28));
    filterCol.removeFromTop (4);
    for (auto& button : filterTypeButtons)
        button.setBounds (filterCol.removeFromTop (24));

    filterCol.removeFromTop (8);
    cutoffLabel.setBounds (filterCol.removeFromTop (14));
    auto cutoffSize = filterCol.getWidth ();
    cutoffSlider.setBounds (filterCol.removeFromTop (cutoffSize));

    // --- Column 3: ADSRs stacked ---
    auto adsrCol = leftInner.removeFromLeft (col3W).reduced (4);
    adsrControls[0].titleLabel.setBounds (adsrCol.removeFromTop (28));
    adsrCol.removeFromTop (4); // gap after header line
    auto knobColWidth = adsrCol.getWidth () / 4;
    auto titleH = 18;
    auto labelH = 14;
    auto sliderH = knobColWidth + 14; // rotary + text box below

    for (size_t e = 0; e < numAdsrs; ++e)
    {
        if (e > 0)
            adsrCol.removeFromTop (12);

        auto& ctrl = adsrControls[e];
        if (e > 0)
        {
            ctrl.titleLabel.setBounds (adsrCol.removeFromTop (titleH));
        }

        ctrl.display.setBounds (adsrCol.removeFromTop (50));
        adsrCol.removeFromTop (3);

        auto labelRow = adsrCol.removeFromTop (labelH);
        auto adsrArea = adsrCol.removeFromTop (sliderH);
        auto labelWidth = labelRow.getWidth () / 4;

        ctrl.attackLabel.setBounds (labelRow.removeFromLeft (labelWidth));
        ctrl.decayLabel.setBounds (labelRow.removeFromLeft (labelWidth));
        ctrl.sustainLabel.setBounds (labelRow.removeFromLeft (labelWidth));
        ctrl.releaseLabel.setBounds (labelRow.removeFromLeft (labelWidth));

        ctrl.attackSlider.setBounds (adsrArea.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.decaySlider.setBounds (adsrArea.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.sustainSlider.setBounds (adsrArea.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.releaseSlider.setBounds (adsrArea.removeFromLeft (knobColWidth).reduced (2, 0));
    }

    // --- Column 4: LFOs stacked ---
    auto lfoCol = leftInner.reduced (4);
    lfoControls[0].titleLabel.setBounds (lfoCol.removeFromTop (28));
    lfoCol.removeFromTop (4); // gap after header line

    for (size_t l = 0; l < numLfos; ++l)
    {
        if (l > 0)
            lfoCol.removeFromTop (12);

        auto& ctrl = lfoControls[l];
        if (l > 0)
        {
            ctrl.titleLabel.setBounds (lfoCol.removeFromTop (titleH));
        }

        ctrl.visualiser.setBounds (lfoCol.removeFromTop (45));
        lfoCol.removeFromTop (4);

        // Labels: Rate | Depth
        auto labelRow = lfoCol.removeFromTop (labelH);
        ctrl.rateLabel.setBounds (labelRow.removeFromLeft (knobColWidth));
        ctrl.depthLabel.setBounds (labelRow.removeFromLeft (knobColWidth));
        ctrl.shapeLabel.setBounds (labelRow);

        // Controls: Rate knob | Depth knob | Shape label + buttons (vertical)
        auto shapeButtonH = static_cast<int> (waveShapeNames.size ()) * 20;
        auto controlH = juce::jmax (sliderH, shapeButtonH);
        auto controlRow = lfoCol.removeFromTop (controlH);
        ctrl.rateSlider.setBounds (controlRow.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.depthSlider.setBounds (controlRow.removeFromLeft (knobColWidth).reduced (2, 0));
        auto shapeCol = controlRow;
        for (auto& button : ctrl.shapeButtons)
            button.setBounds (shapeCol.removeFromTop (20));
    }

    auto matrixBounds = getLocalBounds ().reduced (4);
    matrixBounds.removeFromTop (26);
    matrixBounds.removeFromBottom (82);
    modMatrixPanel->setBounds (matrixBounds.removeFromRight (170));
}

void ModMatrixPanel::resized ()
{
    auto& modMatrixLabel = editor.modMatrixLabel;
    auto& modDestHeaders = editor.modDestHeaders;
    auto& modSourceRowLabels = editor.modSourceRowLabels;
    auto& modSliders = editor.modSliders;

    auto modInner = getLocalBounds ().reduced (6);
    modMatrixLabel.setBounds (modInner.removeFromTop (28));

    modInner.removeFromTop (8);

    const auto rowLabelWidth = 40;
    const auto knobSize = 50;

    auto headerRow = modInner.removeFromTop (20);
    headerRow.removeFromLeft (rowLabelWidth);
    for (size_t d = 0; d < numModDests; ++d)
        modDestHeaders[d].setBounds (headerRow.removeFromLeft (knobSize));

    modInner.removeFromTop (4);

    for (size_t e = 0; e < numModSources; ++e)
    {
        auto row = modInner.removeFromTop (knobSize);
        modSourceRowLabels[e].setBounds (row.removeFromLeft (rowLabelWidth).withHeight (knobSize));
        for (size_t d = 0; d < numModDests; ++d)
            modSliders[e][d].setBounds (row.removeFromLeft (knobSize));
        modInner.removeFromTop (4);
    }

    constexpr auto helperButtonHeight = 24;
    constexpr auto helperSpacing = 4;
    constexpr auto rateLabelHeight = 18;
    constexpr auto rateSliderHeight = 64;
    constexpr auto helperControlsHeight =
        2 * (helperButtonHeight + helperSpacing) + helperSpacing + rateLabelHeight + rateSliderHeight;
    auto helperArea = modInner.removeFromBottom (helperControlsHeight);
    for (auto& helper : editor.manualTestHelpers)
    {
        helper.button.setBounds (helperArea.removeFromTop (helperButtonHeight));
        helperArea.removeFromTop (helperSpacing);
    }
    helperArea.removeFromTop (helperSpacing);
    editor.manualTestRateLabel.setBounds (helperArea.removeFromTop (rateLabelHeight));
    editor.manualTestRateSlider.setBounds (helperArea.removeFromTop (rateSliderHeight));
}

void PluginEditor::setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text,
                                juce::AudioProcessor& audioProcessor, const juce::String& paramId,
                                std::unique_ptr<SliderAttachment>& attachment)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14);
    setDoubleClickDefault (slider, audioProcessor, paramId);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);

    attachment = std::make_unique<SliderAttachment> (Parameters::getParameter (audioProcessor, paramId), slider);
}

void PluginEditor::updateAdsrDisplay (size_t index)
{
    auto& ctrl = adsrControls[index];
    ctrl.display.setParameters (
        static_cast<float> (ctrl.attackSlider.getValue ()), static_cast<float> (ctrl.decaySlider.getValue ()),
        static_cast<float> (ctrl.sustainSlider.getValue ()), static_cast<float> (ctrl.releaseSlider.getValue ()));
}

} // namespace juzi
