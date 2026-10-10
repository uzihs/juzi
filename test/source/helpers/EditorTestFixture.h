#pragma once

#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "PluginEditorTestAccess.h"
#include "SynthHarness.h"
#include "UiDriver.h"

#include <memory>

namespace juzi::test
{

class EditorTestFixture : public ::testing::Test
{
protected:
    void SetUp() override
    {
        processor = std::make_unique<PluginProcessor>();
        processor->presetManager.setPresetsDirectory (presets.getFile());
        processor->prepareToPlay (48000.0, 512);
        editor.reset (dynamic_cast<PluginEditor*> (processor->createEditor()));
        ASSERT_NE (editor, nullptr);
        editor->setVisible (true);
    }

    void TearDown() override
    {
        editor.reset();
        ui::pumpMessages();
    }

    TemporaryDirectory presets;
    std::unique_ptr<PluginProcessor> processor;
    std::unique_ptr<PluginEditor> editor;
};

inline void setPlainParameter (PluginProcessor& processor, const juce::String& id, float value)
{
    auto* parameter = processor.apvts.getParameter (id);
    jassert (parameter != nullptr);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

inline float getPlainParameter (PluginProcessor& processor, const juce::String& id)
{
    auto* parameter = processor.apvts.getParameter (id);
    jassert (parameter != nullptr);
    return parameter->convertFrom0to1 (parameter->getValue());
}

} // namespace juzi::test
