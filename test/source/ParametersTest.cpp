#include <gtest/gtest.h>
#include <juzi/juzi.h>

TEST (ParametersTest, OutputVolumeUsesDecibelRange)
{
    juzi::PluginProcessor processor;

    auto* outputVolumeParam = dynamic_cast<juce::AudioParameterFloat*> (
        processor.apvts.getParameter (juzi::Parameters::outputVolumeId));

    ASSERT_NE (outputVolumeParam, nullptr);
    EXPECT_FLOAT_EQ (outputVolumeParam->range.start, -60.0f);
    EXPECT_FLOAT_EQ (outputVolumeParam->range.end, 0.0f);
    EXPECT_NEAR (outputVolumeParam->get(), juce::Decibels::gainToDecibels (0.8f), 0.0001f);
}
