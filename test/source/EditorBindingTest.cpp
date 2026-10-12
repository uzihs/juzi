#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/EditorTestFixture.h"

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
    auto* parameter = processor.apvts.getParameter (id);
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
        auto* parameter = processor->apvts.getParameter (binding.id);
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

    auto& lfos = PluginEditorTestAccess::lfos (*editor);
    const auto adsrTitleX = editor->getLocalPoint (&adsrs[0].titleLabel, juce::Point<int> ()).getX ();
    const auto lfoTitleX = editor->getLocalPoint (&lfos[0].titleLabel, juce::Point<int> ()).getX ();
    EXPECT_LT (adsrTitleX, lfoTitleX);
    EXPECT_LT (adsrs[0].titleLabel.getY (), adsrs[1].titleLabel.getY ());
    EXPECT_LT (lfos[0].titleLabel.getY (), lfos[1].titleLabel.getY ());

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
    EXPECT_TRUE (PluginEditorTestAccess::cutoffSlider (*editor).getTextFromValue (440.0).endsWith (" Hz"));
    EXPECT_EQ (PluginEditorTestAccess::modulationSliders (*editor)[0][0].getTextFromValue (0.0), "0.00");
    EXPECT_EQ (PluginEditorTestAccess::modulationSliders (*editor)[0][0].getTextFromValue (-0.2), "-0.20");

    auto& adsr = PluginEditorTestAccess::adsrs (*editor)[0];
    EXPECT_FALSE (adsr.attackSlider.getTextFromValue (0.25).isEmpty ());
    EXPECT_FALSE (adsr.sustainSlider.getTextFromValue (0.5).isEmpty ());
}
