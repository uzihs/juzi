#include "../include/PluginEditor.h"
#include "../include/PluginProcessor.h"
#include <Version.h>

namespace juzi
{

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (p),
      processorRef (p),
      keyboardComponent (p.keyboardState,
                         juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);

    versionLabel.setText (juce::String ("juzi ") + versionString
                              + " (" + juce::String (buildNumber) + ")",
                          juce::dontSendNotification);
    versionLabel.setFont (juce::FontOptions (14.0f));
    versionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (versionLabel);

    // Wave shape radio buttons
    for (size_t i = 0; i < waveShapeButtons.size(); ++i)
    {
        waveShapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
        waveShapeButtons[i].setRadioGroupId (waveShapeRadioGroupId);
        waveShapeButtons[i].onClick = [this, i] {
            waveShapeButtons[i].setToggleState (true, juce::dontSendNotification);
            waveShapeParamAttachment->setValueAsCompleteGesture (static_cast<float> (i));
        };
        addAndMakeVisible (waveShapeButtons[i]);
    }

    waveShapeLabel.setText ("WAVE", juce::dontSendNotification);
    waveShapeLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    waveShapeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (waveShapeLabel);

    waveShapeParamAttachment = std::make_unique<juce::ParameterAttachment> (
        *p.apvts.getParameter (Parameters::waveShapeId),
        [this] (float newValue) {
            auto index = static_cast<int> (std::round (newValue));
            for (size_t i = 0; i < waveShapeButtons.size(); ++i)
                waveShapeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                    juce::dontSendNotification);
        },
        nullptr);
    waveShapeParamAttachment->sendInitialUpdate();

    // Filter type radio buttons
    for (size_t i = 0; i < filterTypeButtons.size(); ++i)
    {
        filterTypeButtons[i].setButtonText (filterTypeNames[static_cast<int> (i)]);
        filterTypeButtons[i].setRadioGroupId (filterTypeRadioGroupId);
        filterTypeButtons[i].onClick = [this, i] {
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
        *p.apvts.getParameter (Parameters::filterTypeId),
        [this] (float newValue) {
            auto index = static_cast<int> (std::round (newValue));
            for (size_t i = 0; i < filterTypeButtons.size(); ++i)
                filterTypeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                     juce::dontSendNotification);
        },
        nullptr);
    filterTypeParamAttachment->sendInitialUpdate();

    // Cutoff knob
    cutoffSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    cutoffSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    cutoffSlider.setTextValueSuffix (" Hz");
    addAndMakeVisible (cutoffSlider);

    cutoffLabel.setText ("Cutoff", juce::dontSendNotification);
    cutoffLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (cutoffLabel);

    cutoffAttachment = std::make_unique<SliderAttachment> (p.apvts, Parameters::cutoffId, cutoffSlider);

    // ADSR sliders
    for (size_t e = 0; e < numAdsrs; ++e)
    {
        auto& ctrl = adsrControls[e];
        ctrl.titleLabel.setText ("ADSR " + juce::String (e + 1), juce::dontSendNotification);
        ctrl.titleLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        ctrl.titleLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (ctrl.titleLabel);

        setupSlider (ctrl.attackSlider,  ctrl.attackLabel,  "Attack",
                    p.apvts, Parameters::attackId (static_cast<int> (e)),  ctrl.attackAttachment);
        setupSlider (ctrl.decaySlider,   ctrl.decayLabel,   "Decay",
                    p.apvts, Parameters::decayId (static_cast<int> (e)),   ctrl.decayAttachment);
        setupSlider (ctrl.sustainSlider, ctrl.sustainLabel, "Sustain",
                    p.apvts, Parameters::sustainId (static_cast<int> (e)), ctrl.sustainAttachment);
        setupSlider (ctrl.releaseSlider, ctrl.releaseLabel, "Release",
                    p.apvts, Parameters::releaseId (static_cast<int> (e)), ctrl.releaseAttachment);

        ctrl.attackSlider.onValueChange  = [this, e] { updateAdsrDisplay (e); };
        ctrl.decaySlider.onValueChange   = [this, e] { updateAdsrDisplay (e); };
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

        setupSlider (ctrl.rateSlider,  ctrl.rateLabel,  "Rate",
                    p.apvts, Parameters::lfoRateId (static_cast<int> (l)),  ctrl.rateAttachment);
        ctrl.rateSlider.setTextValueSuffix (" Hz");
        setupSlider (ctrl.depthSlider, ctrl.depthLabel, "Depth",
                    p.apvts, Parameters::lfoDepthId (static_cast<int> (l)), ctrl.depthAttachment);

        ctrl.shapeLabel.setText ("Shape", juce::dontSendNotification);
        ctrl.shapeLabel.setFont (juce::FontOptions (12.0f));
        ctrl.shapeLabel.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (ctrl.shapeLabel);

        for (size_t i = 0; i < ctrl.shapeButtons.size(); ++i)
        {
            ctrl.shapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
            ctrl.shapeButtons[i].setRadioGroupId (lfoShapeRadioGroupId + static_cast<int> (l));
            ctrl.shapeButtons[i].onClick = [this, l, i] {
                lfoControls[l].shapeButtons[i].setToggleState (true, juce::dontSendNotification);
                lfoControls[l].shapeParamAttachment->setValueAsCompleteGesture (static_cast<float> (i));
            };
            addAndMakeVisible (ctrl.shapeButtons[i]);
        }

        ctrl.shapeParamAttachment = std::make_unique<juce::ParameterAttachment> (
            *p.apvts.getParameter (Parameters::lfoShapeId (static_cast<int> (l))),
            [this, l] (float newValue) {
                auto index = static_cast<int> (std::round (newValue));
                for (size_t i = 0; i < lfoControls[l].shapeButtons.size(); ++i)
                    lfoControls[l].shapeButtons[i].setToggleState (static_cast<int> (i) == index,
                                                                   juce::dontSendNotification);
            },
            nullptr);
        ctrl.shapeParamAttachment->sendInitialUpdate();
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
            addAndMakeVisible (modSliders[e][d]);

            modAttachments[e][d] = std::make_unique<SliderAttachment> (
                p.apvts, Parameters::modId (static_cast<int> (e), static_cast<int> (d)), modSliders[e][d]);
        }
    }

    // --- Oscilloscope (triggered live display) ---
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

    keyboardComponent.setAvailableRange (21, 108);
    addAndMakeVisible (keyboardComponent);
    setSize (900, 760);
}

PluginEditor::~PluginEditor()
{
    processorRef.oscVisualiser.store (nullptr);
    for (size_t l = 0; l < numLfos; ++l)
        processorRef.lfoVisualisers[l].store (nullptr);

    setLookAndFeel (nullptr);
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (JuziLookAndFeel::bgDark);

    auto bounds = getLocalBounds().reduced (4);
    bounds.removeFromTop (18);
    bounds.removeFromBottom (82); // keyboard

    // Split: left panel and right mod matrix
    auto modPanel  = bounds.removeFromRight (170);
    auto leftPanel = bounds;

    // Left panel border
    g.setColour (JuziLookAndFeel::divider);
    g.drawRoundedRectangle (leftPanel.toFloat(), 6.0f, 1.5f);

    // Vertical dividers inside left panel
    auto inner = leftPanel.reduced (2);
    auto col1W = 80;
    auto col2W = 80;
    auto remainW = inner.getWidth() - col1W - col2W;
    auto col3W = remainW * 11 / 20;
    auto col1X = inner.getX() + col1W;
    auto col2X = col1X + col2W;
    auto col3X = col2X + col3W;

    g.setColour (JuziLookAndFeel::divider);
    g.drawVerticalLine (col1X, static_cast<float> (inner.getY()), static_cast<float> (inner.getBottom()));
    g.drawVerticalLine (col2X, static_cast<float> (inner.getY()), static_cast<float> (inner.getBottom()));
    g.drawVerticalLine (col3X, static_cast<float> (inner.getY()), static_cast<float> (inner.getBottom()));

    // Horizontal dividers between ADSRs
    auto adsrArea = inner.withLeft (col2X).withRight (col3X).reduced (4);
    auto knobColW = adsrArea.getWidth() / 4;
    auto adsrSectionH = 18 + 14 + knobColW + 14;  // titleH + labelH + sliderH
    auto adsrTopPad = 8;
    auto adsrGap = 12;

    for (size_t d = 1; d < numAdsrs; ++d)
    {
        auto divY = adsrArea.getY() + adsrTopPad + static_cast<int> (d) * adsrSectionH
                    + (static_cast<int> (d) - 1) * adsrGap + adsrGap / 2;
        g.drawHorizontalLine (divY, static_cast<float> (col2X + 4), static_cast<float> (col3X - 4));
    }

    // Horizontal dividers between LFOs
    auto lfoArea = inner.withLeft (col3X).reduced (4);
    auto lfoShapeH = static_cast<int> (waveShapeNames.size()) * 20;
    auto lfoSectionH = 18 + 14 + juce::jmax (knobColW + 14, lfoShapeH);
    for (size_t d = 1; d < numLfos; ++d)
    {
        auto divY = lfoArea.getY() + adsrTopPad + static_cast<int> (d) * lfoSectionH
                    + (static_cast<int> (d) - 1) * adsrGap + adsrGap / 2;
        g.drawHorizontalLine (divY, static_cast<float> (col3X + 4), static_cast<float> (inner.getRight() - 4));
    }

    // Section header underlines
    auto headerY = static_cast<float> (inner.getY() + 28);
    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (inner.getX() + 4), static_cast<float> (col1X - 4));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (col1X + 4), static_cast<float> (col2X - 4));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (col2X + 4), static_cast<float> (col3X - 4));
    g.drawHorizontalLine (static_cast<int> (headerY), static_cast<float> (col3X + 4), static_cast<float> (inner.getRight() - 4));

    // Mod matrix border
    g.setColour (JuziLookAndFeel::divider);
    g.drawRoundedRectangle (modPanel.toFloat().withLeft (modPanel.toFloat().getX() + 4), 6.0f, 1.5f);

    // Mod matrix header underline — align with left panel header line
    auto modInner = modPanel.reduced (6);
    g.setColour (JuziLookAndFeel::accent.withAlpha (0.4f));
    g.drawHorizontalLine (static_cast<int> (headerY),
                          static_cast<float> (modInner.getX() + 4),
                          static_cast<float> (modInner.getRight() - 4));
}

void PluginEditor::resized()
{
    auto area = getLocalBounds();
    versionLabel.setBounds (area.removeFromTop (20));

    // Keyboard at bottom, centred
    auto keyboardArea = area.removeFromBottom (80);
    keyboardComponent.setBounds (keyboardArea.withSizeKeepingCentre (keyboardArea.getWidth(), keyboardArea.getHeight()));

    // Main oscilloscope — full width, just above keyboard
    oscVisualiser.setBounds (area.removeFromBottom (275).reduced (4, 2));

    // Split remaining area: left for synth params, right fixed-width for mod matrix
    auto panelArea = area.reduced (4, 2);
    auto modPanel  = panelArea.removeFromRight (170);
    auto leftPanel = panelArea.withRight (panelArea.getRight () - 4);

    // Left panel columns: WaveShape, Filter fixed; ADSRs gets half of rest, LFOs sized to content
    auto leftInner = leftPanel.reduced (4);
    auto col1W = 80;  // Wave Shape
    auto col2W = 80;  // Filter
    auto remainW = leftInner.getWidth() - col1W - col2W;
    auto col3W = remainW * 11 / 20;  // ADSRs get slightly more

    // --- Column 1: Wave Shape ---
    auto waveCol = leftInner.removeFromLeft (col1W).reduced (4);
    waveShapeLabel.setBounds (waveCol.removeFromTop (28));
    waveCol.removeFromTop (4);
    for (auto& button : waveShapeButtons)
        button.setBounds (waveCol.removeFromTop (24));

    // --- Column 2: Filter ---
    auto filterCol = leftInner.removeFromLeft (col2W).reduced (4);
    filterTypeLabel.setBounds (filterCol.removeFromTop (28));
    filterCol.removeFromTop (4);
    for (auto& button : filterTypeButtons)
        button.setBounds (filterCol.removeFromTop (24));

    filterCol.removeFromTop (8);
    cutoffLabel.setBounds (filterCol.removeFromTop (14));
    auto cutoffSize = filterCol.getWidth() + 20;
    cutoffSlider.setBounds (filterCol.removeFromTop (cutoffSize).reduced (-10, 0));

    // --- Column 3: ADSRs stacked ---
    auto adsrCol = leftInner.removeFromLeft (col3W).reduced (4);
    adsrControls[0].titleLabel.setBounds (adsrCol.removeFromTop (28));
    adsrCol.removeFromTop (4);   // gap after header line
    auto knobColWidth = adsrCol.getWidth() / 4;
    auto titleH  = 18;
    auto labelH  = 14;
    auto sliderH = knobColWidth + 14;  // rotary + text box below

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
        auto knobArea = adsrCol.removeFromTop (sliderH);
        auto labelWidth = labelRow.getWidth() / 4;

        ctrl.attackLabel.setBounds  (labelRow.removeFromLeft (labelWidth));
        ctrl.decayLabel.setBounds   (labelRow.removeFromLeft (labelWidth));
        ctrl.sustainLabel.setBounds (labelRow.removeFromLeft (labelWidth));
        ctrl.releaseLabel.setBounds (labelRow.removeFromLeft (labelWidth));

        ctrl.attackSlider.setBounds  (knobArea.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.decaySlider.setBounds   (knobArea.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.sustainSlider.setBounds (knobArea.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.releaseSlider.setBounds (knobArea.removeFromLeft (knobColWidth).reduced (2, 0));
    }

    // --- Column 4: LFOs stacked ---
    auto lfoCol = leftInner.reduced (4);
    lfoControls[0].titleLabel.setBounds (lfoCol.removeFromTop (28));
    lfoCol.removeFromTop (4);   // gap after header line

    for (size_t l = 0; l < numLfos; ++l)
    {
        if (l > 0)
            lfoCol.removeFromTop (12);

        auto& ctrl = lfoControls[l];
        if (l > 0)
        {
            ctrl.titleLabel.setBounds (lfoCol.removeFromTop (titleH));
        }

        lfoVisualisers[l].setBounds (lfoCol.removeFromTop (45));
        lfoCol.removeFromTop (4);

        // Labels: Rate | Depth
        auto labelRow = lfoCol.removeFromTop (labelH);
        ctrl.rateLabel.setBounds (labelRow.removeFromLeft (knobColWidth));
        ctrl.depthLabel.setBounds (labelRow.removeFromLeft (knobColWidth));
        ctrl.shapeLabel.setBounds (labelRow);

        // Controls: Rate knob | Depth knob | Shape label + buttons (vertical)
        auto shapeButtonH = static_cast<int> (waveShapeNames.size()) * 20;
        auto controlH = juce::jmax (sliderH, shapeButtonH);
        auto controlRow = lfoCol.removeFromTop (controlH);
        ctrl.rateSlider.setBounds (controlRow.removeFromLeft (knobColWidth).reduced (2, 0));
        ctrl.depthSlider.setBounds (controlRow.removeFromLeft (knobColWidth).reduced (2, 0));
        auto shapeCol = controlRow;
        for (auto& button : ctrl.shapeButtons)
            button.setBounds (shapeCol.removeFromTop (20));
    }

    // --- Mod matrix (right panel) ---
    auto modInner = modPanel.reduced (6);
    modMatrixLabel.setBounds (modInner.removeFromTop (28));

    modInner.removeFromTop (8);

    // Grid: row labels on the left, destination headers + knobs to the right
    auto rowLabelWidth = 40;
    auto knobSize      = 50;

    // Header row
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
}

void PluginEditor::setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& text,
                                juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                                std::unique_ptr<SliderAttachment>& attachment)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);

    attachment = std::make_unique<SliderAttachment> (apvts, paramId, slider);
}

void PluginEditor::updateAdsrDisplay (size_t index)
{
    auto& ctrl = adsrControls[index];
    ctrl.display.setParameters (
        static_cast<float> (ctrl.attackSlider.getValue()),
        static_cast<float> (ctrl.decaySlider.getValue()),
        static_cast<float> (ctrl.sustainSlider.getValue()),
        static_cast<float> (ctrl.releaseSlider.getValue()));
}

} // namespace juzi
