#include "../include/PluginEditor.h"
#include "../include/PluginProcessor.h"
#include <Version.h>

namespace juzi
{

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (p), processorRef (p),
      keyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard), sourceMixerPanel (p.apvts),
      filterPanel (p.apvts), adsrPanel (p.apvts), lfoPanel (p), modMatrixPanel (p.apvts)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (sourceMixerPanel);
    addAndMakeVisible (filterPanel);
    addAndMakeVisible (adsrPanel);
    addAndMakeVisible (lfoPanel);
    addAndMakeVisible (modMatrixPanel);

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

    // --- Oscilloscope (triggered live display) ---
    addAndMakeVisible (oscVisualiser);
    processorRef.oscVisualiser.store (&oscVisualiser);

    keyboardComponent.setAvailableRange (21, 108);
    addAndMakeVisible (keyboardComponent);
    setSize (900, 760);
}

PluginEditor::~PluginEditor ()
{
    processorRef.presetManager.removeChangeListener (this);

    processorRef.oscVisualiser.store (nullptr);

    setLookAndFeel (nullptr);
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
    // Main column dividers
    g.drawVerticalLine (colSrcX, static_cast<float> (inner.getY ()), static_cast<float> (inner.getBottom ()));
    g.drawVerticalLine (col2X, static_cast<float> (inner.getY ()), static_cast<float> (inner.getBottom ()));
    g.drawVerticalLine (col3X, static_cast<float> (inner.getY ()), static_cast<float> (inner.getBottom ()));
}

void PluginEditor::resized ()
{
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

    // Main oscilloscope — full width, just above keyboard
    oscVisualiser.setBounds (area.removeFromBottom (275).reduced (4, 2));

    // Split remaining area: left for synth params, right fixed-width for mod matrix
    auto panelArea = area.reduced (4, 2);
    auto modPanel = panelArea.removeFromRight (170);
    auto leftPanel = panelArea.withRight (panelArea.getRight () - 4);

    // Left panel columns: OSC1+OSC2+Mixer (combined 160px), Filter, ADSRs, LFOs
    auto leftInner = leftPanel.reduced (4);
    auto colSrcW = 160; // OSC1 | OSC2 side by side, Mixer below
    auto col2W = 120;   // Filter
    auto remainW = leftInner.getWidth () - colSrcW - col2W;
    auto col3W = remainW * 11 / 20; // ADSRs get slightly more

    sourceMixerPanel.setBounds (leftInner.removeFromLeft (colSrcW));
    filterPanel.setBounds (leftInner.removeFromLeft (col2W));
    adsrPanel.setBounds (leftInner.removeFromLeft (col3W));
    lfoPanel.setBounds (leftInner);
    modMatrixPanel.setBounds (modPanel);
}

} // namespace juzi
