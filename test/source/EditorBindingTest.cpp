#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/EditorTestFixture.h"

#include <cmath>
#include <array>
#include <vector>

namespace
{
using namespace juzi::test;
using juzi::PluginEditorTestAccess;

struct SliderBinding
{
    juce::String id;
    juce::Slider* slider;
};

std::vector<SliderBinding> getSliderBindings (juzi::PluginEditor& editor)
{
    std::vector<SliderBinding> result;
    auto& oscillators = PluginEditorTestAccess::oscillators (editor);
    for (int i = 0; i < static_cast<int> (juzi::numOscs); ++i)
        result.push_back ({juzi::Parameters::oscLevelId (i), &oscillators[static_cast<size_t> (i)].levelSlider});

    result.push_back ({"noiseLevel", &PluginEditorTestAccess::noiseSlider (editor)});
    result.push_back ({"outputVolume", &PluginEditorTestAccess::volumeSlider (editor)});
    result.push_back ({"cutoff", &PluginEditorTestAccess::cutoffSlider (editor)});

    auto& adsrs = PluginEditorTestAccess::adsrs (editor);
    for (int i = 0; i < juzi::numAdsrs; ++i)
    {
        auto& controls = adsrs[static_cast<size_t> (i)];
        result.push_back ({juzi::Parameters::attackId (i), &controls.attackSlider});
        result.push_back ({juzi::Parameters::decayId (i), &controls.decaySlider});
        result.push_back ({juzi::Parameters::sustainId (i), &controls.sustainSlider});
        result.push_back ({juzi::Parameters::releaseId (i), &controls.releaseSlider});
    }

    auto& lfos = PluginEditorTestAccess::lfos (editor);
    for (int i = 0; i < juzi::numLfos; ++i)
    {
        auto& controls = lfos[static_cast<size_t> (i)];
        result.push_back ({juzi::Parameters::lfoRateId (i), &controls.rateSlider});
        result.push_back ({juzi::Parameters::lfoDepthId (i), &controls.depthSlider});
    }

    auto& mod = PluginEditorTestAccess::modulationSliders (editor);
    for (int source = 0; source < juzi::numModSources; ++source)
        for (int dest = 0; dest < juzi::numModDests; ++dest)
            result.push_back ({juzi::Parameters::modId (source, dest),
                               &mod[static_cast<size_t> (source)][static_cast<size_t> (dest)]});

    return result;
}

void checkChoiceButtons (juzi::PluginProcessor& processor, juzi::PluginEditor& editor, const juce::String& id,
                         auto& buttons, int choices)
{
    auto* parameter = juzi::test::findParameter (processor, id);
    ASSERT_NE (parameter, nullptr);
    for (int index = 0; index < choices; ++index)
    {
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (static_cast<float> (index)));
        ui::pumpMessages ();
        for (int i = 0; i < choices; ++i)
            EXPECT_EQ (buttons[static_cast<size_t> (i)].getToggleState (), i == index) << id << " parameter->button";
    }

    ui::Mouse mouse (editor);
    for (int index = 0; index < choices; ++index)
    {
        ASSERT_TRUE (mouse.click (buttons[static_cast<size_t> (index)]));
        EXPECT_EQ (dynamic_cast<juce::AudioParameterChoice*> (parameter)->getIndex (), index)
            << id << " button->parameter";
    }
}
} // namespace

TEST_F (EditorTestFixture, EverySliderIsBoundToItsParameterInBothDirections)
{
    const auto bindings = getSliderBindings (*editor);
    ASSERT_EQ (bindings.size (), 25u);

    for (const auto& binding : bindings)
    {
        SCOPED_TRACE (binding.id);
        auto* parameter = juzi::test::findParameter (*processor, binding.id);
        ASSERT_NE (parameter, nullptr);

        const auto fromParameter = parameter->convertFrom0to1 (0.63f);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (fromParameter));
        ui::pumpMessages ();
        EXPECT_NEAR (binding.slider->getValue (), fromParameter,
                     std::max (1.0e-5, static_cast<double> (parameter->getNormalisableRange ().interval)));

        const auto fromSlider = parameter->getNormalisableRange ().convertFrom0to1 (0.37f);
        binding.slider->setValue (fromSlider, juce::sendNotificationSync);
        EXPECT_NEAR (getPlainParameter (*processor, binding.id), binding.slider->getValue (),
                     std::max (1.0e-5, static_cast<double> (parameter->getNormalisableRange ().interval)));
    }
}

TEST_F (EditorTestFixture, EveryChoiceButtonGroupTracksItsParameterBothWays)
{
    auto& oscillators = PluginEditorTestAccess::oscillators (*editor);
    for (int index = 0; index < static_cast<int> (juzi::numOscs); ++index)
        checkChoiceButtons (*processor, *editor, juzi::Parameters::oscShapeId (index),
                            oscillators[static_cast<size_t> (index)].shapeButtons, 4);

    checkChoiceButtons (*processor, *editor, juzi::Parameters::filterTypeId,
                        PluginEditorTestAccess::filterButtons (*editor), 4);
    auto& lfos = PluginEditorTestAccess::lfos (*editor);
    for (int index = 0; index < juzi::numLfos; ++index)
        checkChoiceButtons (*processor, *editor, juzi::Parameters::lfoShapeId (index),
                            lfos[static_cast<size_t> (index)].shapeButtons, 4);
}

TEST_F (EditorTestFixture, LabelsAndModulationMatrixAlignWithTheirControls)
{
    auto& adsrs = PluginEditorTestAccess::adsrs (*editor);
    for (auto& adsr : adsrs)
    {
        for (const auto& [label, slider] :
             {std::pair{&adsr.attackLabel, &adsr.attackSlider}, std::pair{&adsr.decayLabel, &adsr.decaySlider},
              std::pair{&adsr.sustainLabel, &adsr.sustainSlider}, std::pair{&adsr.releaseLabel, &adsr.releaseSlider}})
        {
            EXPECT_LE (label->getBottom (), slider->getY ());
            EXPECT_NEAR (label->getBoundsInParent ().getCentreX (), slider->getBoundsInParent ().getCentreX (), 2.0f);
        }
    }

    // Modulators read left to right: ENV 1, ENV 2, LFO 1, LFO 2.
    auto& lfos = PluginEditorTestAccess::lfos (*editor);
    EXPECT_LT (adsrs[0].section.getRight (), adsrs[1].section.getX ());
    EXPECT_LT (adsrs[1].section.getRight (), lfos[0].section.getX ());
    EXPECT_LT (lfos[0].section.getRight (), lfos[1].section.getX ());
    EXPECT_EQ (adsrs[0].section.getY (), lfos[1].section.getY ());

    auto& headers = PluginEditorTestAccess::modulationHeaders (*editor);
    auto& rows = PluginEditorTestAccess::modulationRows (*editor);
    auto& sliders = PluginEditorTestAccess::modulationSliders (*editor);
    for (int dest = 0; dest < juzi::numModDests; ++dest)
        for (int source = 0; source < juzi::numModSources; ++source)
            EXPECT_NEAR (
                headers[static_cast<size_t> (dest)].getBoundsInParent ().getCentreX (),
                sliders[static_cast<size_t> (source)][static_cast<size_t> (dest)].getBoundsInParent ().getCentreX (),
                1.0f);

    for (int source = 0; source < juzi::numModSources; ++source)
        EXPECT_NEAR (rows[static_cast<size_t> (source)].getBoundsInParent ().getCentreY (),
                     sliders[static_cast<size_t> (source)][0].getBoundsInParent ().getCentreY (), 1.0f);
}

TEST_F (EditorTestFixture, TextBoxesUseThePlannedParameterFormats)
{
    auto& cutoff = PluginEditorTestAccess::cutoffSlider (*editor);
    EXPECT_EQ (cutoff.getTextFromValue (440.0), "440 Hz");
    EXPECT_EQ (cutoff.getTextFromValue (2000.0), "2.00 kHz");
    EXPECT_NEAR (cutoff.getValueFromText ("1.5 kHz"), 1500.0, 1.0e-6);
    EXPECT_EQ (PluginEditorTestAccess::modulationSliders (*editor)[0][0].getTextFromValue (0.0), "0%");
    EXPECT_EQ (PluginEditorTestAccess::modulationSliders (*editor)[0][0].getTextFromValue (-0.2), "-20%");
    EXPECT_EQ (PluginEditorTestAccess::volumeSlider (*editor).getTextFromValue (-2.5), "-2.5 dB");
    EXPECT_EQ (PluginEditorTestAccess::oscillators (*editor)[0].levelSlider.getTextFromValue (0.5), "50%");

    auto& adsr = PluginEditorTestAccess::adsrs (*editor)[0];
    EXPECT_EQ (adsr.attackSlider.getTextFromValue (0.25), "250 ms");
    EXPECT_EQ (adsr.releaseSlider.getTextFromValue (1.5), "1.50 s");
    EXPECT_NEAR (adsr.decaySlider.getValueFromText ("40 ms"), 0.04, 1.0e-9);
    EXPECT_NEAR (adsr.decaySlider.getValueFromText ("2 s"), 2.0, 1.0e-9);
    EXPECT_EQ (adsr.sustainSlider.getTextFromValue (0.5), "50%");
    EXPECT_EQ (PluginEditorTestAccess::lfos (*editor)[0].rateSlider.getTextFromValue (4.0), "4.00 Hz");
}

TEST_F (EditorTestFixture, FilterResponseFollowsTheFilterControls)
{
    using juzi::FilterResponseDisplay;
    using juzi::FilterType;
    const auto db = [] (FilterType type, float frequency, float cutoff, double rate)
    { return juce::Decibels::gainToDecibels (FilterResponseDisplay::magnitudeAt (type, frequency, cutoff, rate)); };
    EXPECT_FLOAT_EQ (db (FilterType::Off, 50.0f, 1000.0f, 48000.0), 0.0f);
    EXPECT_NEAR (db (FilterType::LowPass, 1000.0f, 1000.0f, 48000.0), -3.01f, 0.01f);
    EXPECT_NEAR (db (FilterType::BandPass, 1000.0f, 1000.0f, 48000.0), -3.01f, 0.01f);
    EXPECT_LT (db (FilterType::HighPass, 100.0f, 1000.0f, 48000.0), -35.0f);

    // Matches the prewarped digital filter near Nyquist, not the analogue prototype.
    EXPECT_NEAR (db (FilterType::LowPass, 20000.0f, 10000.0f, 48000.0), -27.5f, 0.1f);
    EXPECT_NEAR (db (FilterType::LowPass, 20000.0f, 10000.0f, 0.0), -12.3f, 0.1f);
    EXPECT_TRUE (std::isfinite (db (FilterType::HighPass, 20000.0f, 2000.0f, 32000.0)));

    // The editor draws the curve at the processor's sample rate.
    EXPECT_DOUBLE_EQ (PluginEditorTestAccess::filterResponse (*editor).getSampleRate (), processor->getSampleRate ());

    auto& display = PluginEditorTestAccess::filterResponse (*editor);
    const auto snapshotFor = [&] (int type, float cutoff)
    {
        setPlainParameter (*processor, "filterType", static_cast<float> (type));
        setPlainParameter (*processor, "cutoff", cutoff);
        ui::pumpMessages ();
        return ui::snapshot (display);
    };
    // The high end of the curve: flat at 0 dB with the filter off, at the bottom for a 200 Hz low-pass.
    const auto highEndTop = display.getLocalBounds ().removeFromRight (40).removeFromTop (display.getHeight () / 2);
    const auto filterColour = juzi::JuziLookAndFeel::filterColour;
    const auto off = snapshotFor (static_cast<int> (FilterType::Off), 200.0f);
    EXPECT_GT (ui::countPixelsNear (off, filterColour, 30, highEndTop), 20);
    const auto lowPass = snapshotFor (static_cast<int> (FilterType::LowPass), 200.0f);
    EXPECT_EQ (ui::countPixelsNear (lowPass, filterColour, 30, highEndTop), 0);
}
