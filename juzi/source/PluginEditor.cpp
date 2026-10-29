#include "../include/PluginEditor.h"
#include "../include/PluginProcessor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include <Version.h>
#include <cmath>
#include <utility>

namespace juzi
{
namespace
{
constexpr int outerMargin = 16;
constexpr int sectionGap = 12;
constexpr int headerHeight = 52;
constexpr int sourcesRowHeight = 160;
constexpr int modulatorsRowHeight = 206;
constexpr int routingRowHeight = 190;
constexpr int rowGap = 8;
constexpr int segmentHeight = 30;
constexpr int knobLabelHeight = 14;
constexpr int knobHeight = 62; // dial plus value text box
constexpr int knobColumnHeight = knobLabelHeight + knobHeight;
constexpr int knobColumnWidth = 64;
constexpr int modRowHeight = 24;
constexpr int modLabelWidth = 114; // lines up with the header space after the "MODULATION" title
constexpr int modColumnGap = 24;
constexpr int wheelWidth = 30;
constexpr int whiteKeysVisible = 29; // four octaves plus the top C
constexpr int lowestKeyMin = 24;     // C1
constexpr int lowestKeyMax = 60;     // C4, so the window still ends at C8

void setDoubleClickDefault (juce::Slider& slider, juce::AudioProcessorValueTreeState& state,
                            const juce::String& parameterId)
{
    auto* parameter = state.getParameter (parameterId);
    jassert (parameter != nullptr);

    if (parameter != nullptr)
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue ()));
}

// ── Value text ─────────────────────────────────────────────
double parseNumber (const juce::String& text)
{
    return text.removeCharacters ("+%").trim ().getDoubleValue ();
}

juce::String formatPercent (double value)
{
    return juce::String (juce::roundToInt (value * 100.0)) + "%";
}

juce::String formatSignedPercent (double value)
{
    const auto percent = juce::roundToInt (value * 100.0);
    return (percent > 0 ? "+" : "") + juce::String (percent) + "%";
}

double parsePercent (const juce::String& text)
{
    return parseNumber (text) / 100.0;
}

juce::String formatTime (double seconds)
{
    return seconds < 1.0 ? juce::String (juce::roundToInt (seconds * 1000.0)) + " ms"
                         : juce::String (seconds, 2) + " s";
}

double parseTime (const juce::String& text)
{
    return text.containsIgnoreCase ("ms") ? parseNumber (text) / 1000.0 : parseNumber (text);
}

juce::String formatFrequency (double hz)
{
    return hz < 1000.0 ? juce::String (juce::roundToInt (hz)) + " Hz" : juce::String (hz / 1000.0, 2) + " kHz";
}

double parseFrequency (const juce::String& text)
{
    return text.containsIgnoreCase ("k") ? parseNumber (text) * 1000.0 : parseNumber (text);
}

juce::String formatRate (double hz)
{
    return juce::String (hz, 2) + " Hz";
}

juce::String formatDecibels (double db)
{
    return juce::String (db, 1) + " dB";
}

void setValueFormat (juce::Slider& slider, juce::String (*toText) (double), double (*fromText) (const juce::String&))
{
    // Set after the attachment, which installs the parameter's own text functions.
    slider.textFromValueFunction = toText;
    slider.valueFromTextFunction = fromText;
    slider.updateText ();
}

// ── Layout ─────────────────────────────────────────────────
template <size_t N>
std::array<juce::Rectangle<int>, N> splitColumns (juce::Rectangle<int> row, const std::array<float, N>& weights,
                                                  int gap)
{
    auto totalWeight = 0.0f;
    for (auto weight : weights)
        totalWeight += weight;

    const auto available = static_cast<float> (row.getWidth () - gap * static_cast<int> (N - 1));
    std::array<juce::Rectangle<int>, N> columns;
    for (size_t i = 0; i < N; ++i)
    {
        if (i + 1 == N)
        {
            columns[i] = row;
            break;
        }

        columns[i] = row.removeFromLeft (juce::roundToInt (available * weights[i] / totalWeight));
        row.removeFromLeft (gap);
    }
    return columns;
}

void layoutKnob (juce::Label& label, juce::Slider& slider, juce::Rectangle<int> column)
{
    column = column.withSizeKeepingCentre (column.getWidth (), knobColumnHeight);
    label.setBounds (column.removeFromTop (knobLabelHeight));
    slider.setBounds (column);
}

template <size_t N> void layoutSegments (std::array<SegmentButton, N>& buttons, juce::Rectangle<int> row)
{
    const auto width = row.getWidth () / static_cast<int> (N);
    for (size_t i = 0; i < N; ++i)
        buttons[i].setBounds (i + 1 < N ? row.removeFromLeft (width) : row);
}

void styleCaption (juce::Label& label, const juce::String& text, float size = 11.0f)
{
    label.setText (text, juce::dontSendNotification);
    label.setFont (juce::FontOptions (size));
    label.setColour (juce::Label::textColourId, JuziLookAndFeel::textDim);
    label.setJustificationType (juce::Justification::centred);
}

juce::String modSourceDisplayName (int source)
{
    const auto& info = modSources[static_cast<size_t> (source)];
    switch (info.type)
    {
    case ModSourceType::ADSR:
        return "ENV " + juce::String (info.typeIndex + 1);
    case ModSourceType::LFO:
        return "LFO " + juce::String (info.typeIndex + 1);
    case ModSourceType::ModWheel:
        return "MOD WHEEL";
    }
    return {};
}

juce::Colour modSourceColour (int source)
{
    switch (modSources[static_cast<size_t> (source)].type)
    {
    case ModSourceType::ADSR:
        return JuziLookAndFeel::envColour;
    case ModSourceType::LFO:
        return JuziLookAndFeel::lfoColour;
    case ModSourceType::ModWheel:
        return JuziLookAndFeel::wheelColour;
    }
    return JuziLookAndFeel::textDim;
}

void setupWheel (juce::Slider& wheel, juce::Label& label, const juce::String& name, const juce::String& caption,
                 double maximum, double centre)
{
    wheel.setName (name);
    wheel.setTitle (name);
    wheel.setSliderStyle (juce::Slider::LinearVertical);
    wheel.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    wheel.setRange (0.0, maximum, 1.0);
    wheel.setValue (centre, juce::dontSendNotification);
    wheel.setColour (juce::Slider::trackColourId, JuziLookAndFeel::wheelColour);
    wheel.getProperties ().set (JuziLookAndFeel::wheelProperty, true);
    styleCaption (label, caption, 10.0f);
}
} // namespace

juce::AudioProcessorEditor* PluginProcessor::createEditor ()
{
    return std::make_unique<PluginEditor> (*this).release ();
}

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (p), processorRef (p),
      keyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);

    setupHeader ();
    setupSources ();
    setupModulators ();
    setupModMatrix ();
    setupKeyboardRow ();
    // Controls built their text boxes before joining the editor; rebuild them with this look and feel.
    sendLookAndFeelChange ();

    setSize (editorWidth, editorHeight);
    startTimerHz (30);
    if (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        if (auto* holder = juce::StandalonePluginHolder::getInstance ())
            midiConnection = std::make_unique<PlayMidiConnection> (holder->deviceManager);
}

PluginEditor::~PluginEditor ()
{
    midiConnection.reset ();
    stopTimer ();
    for (auto& helper : manualTestHelpers)
        stopManualTestHelper (helper);
    processorRef.presetManager.removeChangeListener (this);

    setLookAndFeel (nullptr);
}

void PluginEditor::setupKnob (juce::Component& parent, juce::Slider& slider, juce::Label& label,
                              const juce::String& text, juce::Colour colour, const juce::String& paramId,
                              std::unique_ptr<SliderAttachment>& attachment)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    slider.setTitle (text);
    parent.addAndMakeVisible (slider);

    styleCaption (label, text);
    parent.addAndMakeVisible (label);

    attachment = std::make_unique<SliderAttachment> (processorRef.apvts, paramId, slider);
    setDoubleClickDefault (slider, processorRef.apvts, paramId);
}

void PluginEditor::setupChoice (juce::Component& parent, SegmentButtons& buttons, juce::Colour colour,
                                const juce::String& paramId, std::unique_ptr<juce::ParameterAttachment>& attachment,
                                std::function<void (int)> onChoiceChanged)
{
    for (size_t i = 0; i < buttons.size (); ++i)
    {
        auto& button = buttons[i];
        button.setAccent (colour);
        button.setRadioGroupId (1);
        button.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) |
                                  (i + 1 < buttons.size () ? juce::Button::ConnectedOnRight : 0));
        button.onClick = [&button, &attachment, i]
        {
            button.setToggleState (true, juce::dontSendNotification);
            attachment->setValueAsCompleteGesture (static_cast<float> (i));
        };
        parent.addAndMakeVisible (button);
    }

    attachment = std::make_unique<juce::ParameterAttachment> (
        *processorRef.apvts.getParameter (paramId),
        [&buttons, notifyChoice = std::move (onChoiceChanged)] (float newValue)
        {
            const auto index = juce::roundToInt (newValue);
            for (size_t i = 0; i < buttons.size (); ++i)
                buttons[i].setToggleState (static_cast<int> (i) == index, juce::dontSendNotification);
            if (notifyChoice)
                notifyChoice (index);
        },
        nullptr);
    attachment->sendInitialUpdate ();
}

void PluginEditor::setupHeader ()
{
    logoLabel.setText ("juzi", juce::dontSendNotification);
    logoLabel.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    logoLabel.setColour (juce::Label::textColourId, JuziLookAndFeel::oscColour);
    addAndMakeVisible (logoLabel);

    versionLabel.setText (juce::String (versionString) + " (" + juce::String (buildNumber) + ")",
                          juce::dontSendNotification);
    versionLabel.setFont (juce::FontOptions (12.0f));
    versionLabel.setColour (juce::Label::textColourId, JuziLookAndFeel::textDim);
    versionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (versionLabel);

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

    prevPresetButton.setButtonText ("<");
    prevPresetButton.setTooltip ("Previous preset");
    nextPresetButton.setButtonText (">");
    nextPresetButton.setTooltip ("Next preset");
    prevPresetButton.onClick = [this] { processorRef.presetManager.loadPrevious (); };
    nextPresetButton.onClick = [this] { processorRef.presetManager.loadNext (); };
    savePresetButton.onClick = [this] { promptSavePreset (); };
    savePresetButton.setColour (juce::TextButton::buttonColourId, JuziLookAndFeel::oscColour);
    savePresetButton.setColour (juce::TextButton::textColourOffId, JuziLookAndFeel::bgDark);
    addAndMakeVisible (prevPresetButton);
    addAndMakeVisible (nextPresetButton);
    addAndMakeVisible (savePresetButton);

    processorRef.presetManager.addChangeListener (this);
    refreshPresetCombo ();

    setupKnob (*this, outputVolumeKnob, outputVolumeLabel, "VOLUME", JuziLookAndFeel::oscColour,
               Parameters::outputVolumeId, outputVolumeAttachment);
    outputVolumeKnob.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 16);
    outputVolumeLabel.setFont (juce::FontOptions (10.0f));
    outputVolumeLabel.setJustificationType (juce::Justification::centredRight);
    setValueFormat (outputVolumeKnob, formatDecibels, parseNumber);
}

void PluginEditor::setupSources ()
{
    for (size_t o = 0; o < numOscs; ++o)
    {
        auto& osc = oscControls[o];
        const auto index = static_cast<int> (o);
        osc.section.setTitle ("OSC " + juce::String (index + 1), JuziLookAndFeel::oscColour);
        addAndMakeVisible (osc.section);

        for (size_t i = 0; i < osc.shapeButtons.size (); ++i)
        {
            osc.shapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
            osc.shapeButtons[i].setTooltip (waveShapeNames[static_cast<int> (i)]);
            osc.shapeButtons[i].setIcon (static_cast<WaveShape> (i));
        }
        setupChoice (osc.section, osc.shapeButtons, JuziLookAndFeel::oscColour, Parameters::oscShapeId (index),
                     osc.shapeAttachment,
                     [&osc] (int shape) { osc.preview.setShape (static_cast<WaveShape> (shape)); });

        osc.preview.setColour (JuziLookAndFeel::oscColour);
        osc.section.addAndMakeVisible (osc.preview);

        setupKnob (osc.section, osc.levelSlider, osc.levelLabel, "Level", JuziLookAndFeel::oscColour,
                   Parameters::oscLevelId (index), osc.levelAttachment);
        setValueFormat (osc.levelSlider, formatPercent, parsePercent);
        osc.levelSlider.onValueChange = [&osc] { osc.preview.setDimmed (osc.levelSlider.getValue () <= 0.0); };
        osc.levelSlider.onValueChange ();

        osc.section.onLayout = [&osc] (juce::Rectangle<int>, juce::Rectangle<int> content)
        {
            layoutSegments (osc.shapeButtons, content.removeFromTop (segmentHeight));
            content.removeFromTop (rowGap);
            layoutKnob (osc.levelLabel, osc.levelSlider, content.removeFromRight (knobColumnWidth));
            content.removeFromRight (rowGap);
            osc.preview.setBounds (content.withSizeKeepingCentre (content.getWidth (), 56));
        };
    }

    noiseSection.setTitle ("NOISE", JuziLookAndFeel::oscColour);
    addAndMakeVisible (noiseSection);
    setupKnob (noiseSection, noiseLevelSlider, noiseLevelLabel, "Level", JuziLookAndFeel::oscColour,
               Parameters::noiseLevelId, noiseLevelAttachment);
    setValueFormat (noiseLevelSlider, formatPercent, parsePercent);
    noiseSection.onLayout = [this] (juce::Rectangle<int>, juce::Rectangle<int> content)
    {
        layoutKnob (noiseLevelLabel, noiseLevelSlider,
                    content.withSizeKeepingCentre (knobColumnWidth, content.getHeight ()));
    };

    filterSection.setTitle ("FILTER", JuziLookAndFeel::filterColour);
    addAndMakeVisible (filterSection);

    setupKnob (filterSection, cutoffSlider, cutoffLabel, "Cutoff", JuziLookAndFeel::filterColour, Parameters::cutoffId,
               cutoffAttachment);
    setValueFormat (cutoffSlider, formatFrequency, parseFrequency);
    cutoffSlider.onValueChange = [this] { updateFilterResponse (); };

    static const juce::StringArray filterShortNames{"Off", "LP", "HP", "BP"};
    for (size_t i = 0; i < filterTypeButtons.size (); ++i)
    {
        filterTypeButtons[i].setButtonText (filterShortNames[static_cast<int> (i)]);
        filterTypeButtons[i].setTooltip (filterTypeNames[static_cast<int> (i)]);
    }
    setupChoice (filterSection, filterTypeButtons, JuziLookAndFeel::filterColour, Parameters::filterTypeId,
                 filterTypeParamAttachment, [this] (int) { updateFilterResponse (); });

    filterSection.addAndMakeVisible (filterResponse);
    updateFilterResponse ();

    filterSection.onLayout = [this] (juce::Rectangle<int>, juce::Rectangle<int> content)
    {
        layoutSegments (filterTypeButtons, content.removeFromTop (segmentHeight));
        content.removeFromTop (rowGap);
        layoutKnob (cutoffLabel, cutoffSlider, content.removeFromLeft (knobColumnWidth));
        content.removeFromLeft (rowGap);
        filterResponse.setBounds (content.withSizeKeepingCentre (content.getWidth (), 72));
    };
}

void PluginEditor::setupModulators ()
{
    for (size_t e = 0; e < numAdsrs; ++e)
    {
        auto& env = adsrControls[e];
        const auto index = static_cast<int> (e);
        env.section.setTitle ("ENV " + juce::String (index + 1), JuziLookAndFeel::envColour);
        addAndMakeVisible (env.section);
        env.section.addAndMakeVisible (env.display);

        const auto colour = JuziLookAndFeel::envColour;
        setupKnob (env.section, env.attackSlider, env.attackLabel, "Attack", colour, Parameters::attackId (index),
                   env.attackAttachment);
        setupKnob (env.section, env.decaySlider, env.decayLabel, "Decay", colour, Parameters::decayId (index),
                   env.decayAttachment);
        setupKnob (env.section, env.sustainSlider, env.sustainLabel, "Sustain", colour, Parameters::sustainId (index),
                   env.sustainAttachment);
        setupKnob (env.section, env.releaseSlider, env.releaseLabel, "Release", colour, Parameters::releaseId (index),
                   env.releaseAttachment);
        setValueFormat (env.attackSlider, formatTime, parseTime);
        setValueFormat (env.decaySlider, formatTime, parseTime);
        setValueFormat (env.sustainSlider, formatPercent, parsePercent);
        setValueFormat (env.releaseSlider, formatTime, parseTime);

        for (auto* slider : {&env.attackSlider, &env.decaySlider, &env.sustainSlider, &env.releaseSlider})
            slider->onValueChange = [this, e] { updateAdsrDisplay (e); };
        updateAdsrDisplay (e);

        env.section.onLayout = [&env] (juce::Rectangle<int>, juce::Rectangle<int> content)
        {
            auto knobs = content.removeFromBottom (knobColumnHeight);
            content.removeFromBottom (rowGap);
            env.display.setBounds (content);

            const auto columns = splitColumns<4> (knobs, {1.0f, 1.0f, 1.0f, 1.0f}, 0);
            layoutKnob (env.attackLabel, env.attackSlider, columns[0]);
            layoutKnob (env.decayLabel, env.decaySlider, columns[1]);
            layoutKnob (env.sustainLabel, env.sustainSlider, columns[2]);
            layoutKnob (env.releaseLabel, env.releaseSlider, columns[3]);
        };
    }

    for (size_t l = 0; l < numLfos; ++l)
    {
        auto& lfo = lfoControls[l];
        const auto index = static_cast<int> (l);
        lfo.section.setTitle ("LFO " + juce::String (index + 1), JuziLookAndFeel::lfoColour);
        addAndMakeVisible (lfo.section);

        for (size_t i = 0; i < lfo.shapeButtons.size (); ++i)
        {
            lfo.shapeButtons[i].setButtonText (waveShapeNames[static_cast<int> (i)]);
            lfo.shapeButtons[i].setTooltip (waveShapeNames[static_cast<int> (i)]);
            lfo.shapeButtons[i].setIcon (static_cast<WaveShape> (i));
        }
        setupChoice (lfo.section, lfo.shapeButtons, JuziLookAndFeel::lfoColour, Parameters::lfoShapeId (index),
                     lfo.shapeParamAttachment,
                     [&lfo] (int shape) { lfo.display.setShape (static_cast<WaveShape> (shape)); });

        lfo.display.setColour (JuziLookAndFeel::lfoColour);
        lfo.display.setPhase (0.0f);
        lfo.section.addAndMakeVisible (lfo.display);

        setupKnob (lfo.section, lfo.rateSlider, lfo.rateLabel, "Rate", JuziLookAndFeel::lfoColour,
                   Parameters::lfoRateId (index), lfo.rateAttachment);
        setupKnob (lfo.section, lfo.depthSlider, lfo.depthLabel, "Depth", JuziLookAndFeel::lfoColour,
                   Parameters::lfoDepthId (index), lfo.depthAttachment);
        setValueFormat (lfo.rateSlider, formatRate, parseNumber);
        setValueFormat (lfo.depthSlider, formatPercent, parsePercent);

        lfo.section.onLayout = [&lfo] (juce::Rectangle<int>, juce::Rectangle<int> content)
        {
            layoutSegments (lfo.shapeButtons, content.removeFromTop (segmentHeight - 2));
            content.removeFromTop (rowGap);
            auto knobs = content.removeFromBottom (knobColumnHeight);
            content.removeFromBottom (rowGap);
            lfo.display.setBounds (content);

            const auto columns = splitColumns<2> (knobs, {1.0f, 1.0f}, 0);
            layoutKnob (lfo.rateLabel, lfo.rateSlider, columns[0]);
            layoutKnob (lfo.depthLabel, lfo.depthSlider, columns[1]);
        };
    }
}

void PluginEditor::setupModMatrix ()
{
    modSection.setTitle ("MODULATION", juce::Colours::transparentBlack);
    modSection.setTitleWidth (modLabelWidth - 14);
    addAndMakeVisible (modSection);

    for (size_t d = 0; d < numModDests; ++d)
    {
        auto& header = modDestHeaders[d];
        header.setText (juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x92 ")) +
                            modDestNames[static_cast<int> (d)].toUpperCase (),
                        juce::dontSendNotification);
        header.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        header.setColour (juce::Label::textColourId, JuziLookAndFeel::textDim);
        header.setJustificationType (juce::Justification::centredLeft);
        modSection.addAndMakeVisible (header);
    }

    for (size_t s = 0; s < numModSources; ++s)
    {
        const auto source = static_cast<int> (s);
        const auto colour = modSourceColour (source);
        auto& rowLabel = modSourceRowLabels[s];
        rowLabel.setText (modSourceDisplayName (source), juce::dontSendNotification);
        rowLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        rowLabel.setColour (juce::Label::textColourId, colour);
        rowLabel.setJustificationType (juce::Justification::centredLeft);
        modSection.addAndMakeVisible (rowLabel);

        for (size_t d = 0; d < numModDests; ++d)
        {
            const auto paramId = Parameters::modId (source, static_cast<int> (d));
            auto& slider = modSliders[s][d];
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 16);
            slider.getProperties ().set (JuziLookAndFeel::bipolarProperty, true);
            slider.setColour (juce::Slider::trackColourId, colour);
            slider.setTitle (rowLabel.getText () + " to " + modDestNames[static_cast<int> (d)]);
            modSection.addAndMakeVisible (slider);

            modAttachments[s][d] = std::make_unique<SliderAttachment> (processorRef.apvts, paramId, slider);
            setDoubleClickDefault (slider, processorRef.apvts, paramId);
            setValueFormat (slider, formatSignedPercent, parsePercent);
        }
    }

    modSection.onLayout = [this] (juce::Rectangle<int> headerSpace, juce::Rectangle<int> content)
    {
        const auto headers = splitColumns<numModDests> (headerSpace, {1.0f, 1.0f}, modColumnGap);
        for (size_t d = 0; d < numModDests; ++d)
            modDestHeaders[d].setBounds (headers[d]);

        const auto rowGapHeight = (content.getHeight () - numModSources * modRowHeight) / (numModSources - 1);
        for (size_t s = 0; s < numModSources; ++s)
        {
            auto row = content.removeFromTop (modRowHeight);
            content.removeFromTop (rowGapHeight);
            modSourceRowLabels[s].setBounds (row.removeFromLeft (modLabelWidth));
            const auto columns = splitColumns<numModDests> (row, {1.0f, 1.0f}, modColumnGap);
            for (size_t d = 0; d < numModDests; ++d)
                modSliders[s][d].setBounds (columns[d]);
        }
    };

    scopeSection.setTitle ("SCOPE", JuziLookAndFeel::oscColour);
    addAndMakeVisible (scopeSection);
    oscVisualiser.setName ("Oscilloscope");
    scopeSection.addAndMakeVisible (oscVisualiser);
    scopeSection.onLayout = [this] (juce::Rectangle<int>, juce::Rectangle<int> content)
    { oscVisualiser.setBounds (content); };
}

void PluginEditor::setupKeyboardRow ()
{
    setupWheel (pitchWheel, pitchWheelLabel, "Pitch Bend", "PITCH", 16383.0, 8192.0);
    pitchWheel.getProperties ().set (JuziLookAndFeel::bipolarProperty, true);
    pitchWheel.setTooltip ("Pitch bend, up to 2 semitones either way. Springs back to the centre.");
    pitchWheel.onValueChange = [this]
    { processorRef.setOnScreenPitchWheel (juce::roundToInt (pitchWheel.getValue ())); };
    pitchWheel.onDragEnd = [this] { pitchWheel.setValue (8192.0, juce::sendNotificationSync); };
    addAndMakeVisible (pitchWheel);
    addAndMakeVisible (pitchWheelLabel);

    setupWheel (modWheel, modWheelLabel, "Mod Wheel", "MOD", 127.0, 0.0);
    modWheel.setTooltip ("Mod wheel. Route it in the modulation matrix.");
    modWheel.onValueChange = [this] { processorRef.setOnScreenModWheel (juce::roundToInt (modWheel.getValue ())); };
    addAndMakeVisible (modWheel);
    addAndMakeVisible (modWheelLabel);

    styleCaption (octaveLabel, "OCTAVE", 10.0f);
    addAndMakeVisible (octaveLabel);
    octaveDownButton.setButtonText ("-");
    octaveDownButton.setTooltip ("Octave down");
    octaveDownButton.onClick = [this] { shiftOctave (-1); };
    octaveUpButton.setButtonText ("+");
    octaveUpButton.setTooltip ("Octave up");
    octaveUpButton.onClick = [this] { shiftOctave (1); };
    addAndMakeVisible (octaveDownButton);
    addAndMakeVisible (octaveUpButton);
    styleCaption (octaveRangeLabel, {});
    octaveRangeLabel.setColour (juce::Label::textColourId, JuziLookAndFeel::textColour);
    addAndMakeVisible (octaveRangeLabel);

    keyboardComponent.setOctaveForMiddleC (4);
    keyboardComponent.setScrollButtonsVisible (false);
    addAndMakeVisible (keyboardComponent);
    shiftOctave (0);

    styleCaption (manualTestHelpersLabel, "TEST HELPERS", 10.0f);
    manualTestHelpersLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (manualTestHelpersLabel);

    static const std::array<const char*, 2> helperNames{"Helper 1 \xc2\xb7 Melody", "Helper 2 \xc2\xb7 Chords"};
    for (size_t i = 0; i < manualTestHelpers.size (); ++i)
    {
        auto& helper = manualTestHelpers[i];
        helper.button.setButtonText (juce::String (juce::CharPointer_UTF8 (helperNames[i])));
        helper.button.setClickingTogglesState (true);
        helper.button.setColour (juce::TextButton::buttonOnColourId, JuziLookAndFeel::oscColour);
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
            }
            else
            {
                stopManualTestHelper (activeHelper);
            }
            activeHelper.step = 0;
            activeHelper.nextStepTimeMs = 0.0;
        };
        addAndMakeVisible (helper.button);
    }

    manualTestRateSlider.setName ("Helper Rate");
    manualTestRateSlider.setTitle ("Helper Rate");
    manualTestRateSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    manualTestRateSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 92, 16);
    manualTestRateSlider.setColour (juce::Slider::rotarySliderFillColourId, JuziLookAndFeel::oscColour);
    manualTestRateSlider.setRange (0.5, 10.0);
    manualTestRateSlider.setNumDecimalPlacesToDisplay (2);
    manualTestRateSlider.setTextValueSuffix (" steps/s");
    manualTestRateSlider.setValue (1000.0 / 350.0, juce::dontSendNotification);
    manualTestRateSlider.setDoubleClickReturnValue (true, 1000.0 / 350.0);
    addAndMakeVisible (manualTestRateSlider);
    styleCaption (manualTestRateLabel, "Helper Rate");
    addAndMakeVisible (manualTestRateLabel);
}

void PluginEditor::shiftOctave (int octaves)
{
    // Without scroll buttons the keyboard always starts at its range start, so the range is the visible window.
    lowestVisibleKey = juce::jlimit (lowestKeyMin, lowestKeyMax, lowestVisibleKey + 12 * octaves);
    const auto highestVisibleKey = lowestVisibleKey + 48;
    keyboardComponent.setAvailableRange (lowestVisibleKey, highestVisibleKey);
    octaveRangeLabel.setText (juce::MidiMessage::getMidiNoteName (lowestVisibleKey, true, true, 4) +
                                  juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x93 ")) +
                                  juce::MidiMessage::getMidiNoteName (highestVisibleKey, true, true, 4),
                              juce::dontSendNotification);
    octaveDownButton.setEnabled (lowestVisibleKey > lowestKeyMin);
    octaveUpButton.setEnabled (lowestVisibleKey < lowestKeyMax);
}

void PluginEditor::updatePerformanceWheels ()
{
    // Follow wheels moved on a MIDI controller, unless the user is holding the on-screen one.
    if (!pitchWheel.isMouseButtonDown ())
        pitchWheel.setValue (processorRef.getPitchWheelPosition (), juce::dontSendNotification);
    if (!modWheel.isMouseButtonDown ())
        modWheel.setValue (processorRef.getModWheelPosition (), juce::dontSendNotification);
}

void PluginEditor::timerCallback ()
{
    updateManualTestHelpers (juce::Time::getMillisecondCounterHiRes ());
    updatePerformanceWheels ();

    if (!juce::exactlyEqual (filterResponse.getSampleRate (), processorRef.getSampleRate ()))
        updateFilterResponse ();

    std::array<float, VisualisationBuffer::capacity> samples;
    const auto count = processorRef.oscDisplaySamples.popSamples (samples.data (), static_cast<int> (samples.size ()));
    if (count > 0)
        oscVisualiser.pushSamples (samples.data (), count);

    for (size_t l = 0; l < numLfos; ++l)
    {
        // The LFO previews draw the shape and only need the phase; drain the sample queue so it keeps accepting.
        processorRef.lfoDisplaySamples[l].popSamples (samples.data (), static_cast<int> (samples.size ()));
        lfoControls[l].display.setPhase (processorRef.lfoDisplayPhase[l].load (std::memory_order_relaxed));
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

    const auto keyboardBounds = keyboardComponent.getBounds ();
    g.setColour (JuziLookAndFeel::divider);
    g.drawVerticalLine (helpersDividerX, static_cast<float> (keyboardBounds.getY () + 10),
                        static_cast<float> (keyboardBounds.getBottom () - 10));
}

void PluginEditor::resized ()
{
    auto area = getLocalBounds ().reduced (outerMargin);

    auto header = area.removeFromTop (headerHeight);
    {
        auto logo = header.removeFromLeft (150);
        logoLabel.setBounds (logo.removeFromLeft (60));
        versionLabel.setBounds (logo);

        auto volume = header.removeFromRight (180);
        outputVolumeLabel.setBounds (volume.removeFromLeft (64));
        volume.removeFromLeft (4);
        outputVolumeKnob.setBounds (volume.withSizeKeepingCentre (volume.getWidth (), 44));

        auto presetBar = header.removeFromLeft (juce::jmin (header.getWidth (), 460))
                             .withSizeKeepingCentre (juce::jmin (header.getWidth (), 460), 34);
        prevPresetButton.setBounds (presetBar.removeFromLeft (34));
        presetBar.removeFromLeft (6);
        savePresetButton.setBounds (presetBar.removeFromRight (64));
        presetBar.removeFromRight (6);
        nextPresetButton.setBounds (presetBar.removeFromRight (34));
        presetBar.removeFromRight (6);
        presetCombo.setBounds (presetBar);
    }
    area.removeFromTop (sectionGap);

    const auto sources = splitColumns<4> (area.removeFromTop (sourcesRowHeight), {1.0f, 1.0f, 0.6f, 1.7f}, sectionGap);
    oscControls[0].section.setBounds (sources[0]);
    oscControls[1].section.setBounds (sources[1]);
    noiseSection.setBounds (sources[2]);
    filterSection.setBounds (sources[3]);
    area.removeFromTop (sectionGap);

    const auto modulators =
        splitColumns<4> (area.removeFromTop (modulatorsRowHeight), {1.25f, 1.25f, 1.0f, 1.0f}, sectionGap);
    adsrControls[0].section.setBounds (modulators[0]);
    adsrControls[1].section.setBounds (modulators[1]);
    lfoControls[0].section.setBounds (modulators[2]);
    lfoControls[1].section.setBounds (modulators[3]);
    area.removeFromTop (sectionGap);

    const auto routing = splitColumns<2> (area.removeFromTop (routingRowHeight), {1.4f, 1.0f}, sectionGap);
    modSection.setBounds (routing[0]);
    scopeSection.setBounds (routing[1]);
    area.removeFromTop (sectionGap);

    // Keyboard row: octave controls | keyboard | test helpers
    auto octave = area.removeFromLeft (92).withSizeKeepingCentre (92, 72);
    octaveLabel.setBounds (octave.removeFromTop (14));
    octave.removeFromTop (6);
    auto octaveButtons = octave.removeFromTop (30);
    octaveDownButton.setBounds (octaveButtons.removeFromLeft (44));
    octaveUpButton.setBounds (octaveButtons.removeFromRight (44));
    octave.removeFromTop (6);
    octaveRangeLabel.setBounds (octave);
    area.removeFromLeft (sectionGap);

    // Pitch and mod wheels, left of the keyboard as on a hardware synth.
    for (auto [wheel, label] : {std::pair{&pitchWheel, &pitchWheelLabel}, std::pair{&modWheel, &modWheelLabel}})
    {
        auto column = area.removeFromLeft (wheelWidth);
        label->setBounds (column.removeFromTop (knobLabelHeight));
        wheel->setBounds (column.reduced (0, 4));
        area.removeFromLeft (rowGap);
    }
    area.removeFromLeft (sectionGap - rowGap);

    layoutKnob (manualTestRateLabel, manualTestRateSlider, area.removeFromRight (92));
    area.removeFromRight (rowGap);
    auto helpers = area.removeFromRight (158).withSizeKeepingCentre (158, 14 + 6 + 32 + 6 + 32);
    manualTestHelpersLabel.setBounds (helpers.removeFromTop (14));
    for (auto& helper : manualTestHelpers)
    {
        helpers.removeFromTop (6);
        helper.button.setBounds (helpers.removeFromTop (32));
    }
    area.removeFromRight (sectionGap);
    helpersDividerX = area.getRight ();
    area.removeFromRight (sectionGap + 1);

    keyboardComponent.setBounds (area);
    keyboardComponent.setKeyWidth (static_cast<float> (area.getWidth ()) / static_cast<float> (whiteKeysVisible));
}

void PluginEditor::updateAdsrDisplay (size_t index)
{
    auto& ctrl = adsrControls[index];
    ctrl.display.setParameters (
        static_cast<float> (ctrl.attackSlider.getValue ()), static_cast<float> (ctrl.decaySlider.getValue ()),
        static_cast<float> (ctrl.sustainSlider.getValue ()), static_cast<float> (ctrl.releaseSlider.getValue ()));
}

void PluginEditor::updateFilterResponse ()
{
    filterResponse.setFilter (static_cast<FilterType> (processorRef.parameters.filterType.getIndex ()),
                              static_cast<float> (cutoffSlider.getValue ()), processorRef.getSampleRate ());
}

} // namespace juzi
