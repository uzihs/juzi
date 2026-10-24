#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include <vector>

namespace
{
class TestProcessor final : public juce::AudioProcessor
{
public:
    void prepareToPlay (double, int) override {}
    void releaseResources () override {}
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor () override { return nullptr; }
    bool hasEditor () const override { return false; }
    const juce::String getName () const override { return "Test"; }
    bool acceptsMidi () const override { return false; }
    bool producesMidi () const override { return false; }
    double getTailLengthSeconds () const override { return 0.0; }
    int getNumPrograms () override { return 1; }
    int getCurrentProgram () override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

class RecordingVisitor final : public juzi::JuceParameterVisitor
{
public:
    void visit (juce::AudioParameterBool& p) override { visited.push_back ("bool:" + p.paramID); }
    void visit (juce::AudioParameterFloat& p) override { visited.push_back ("float:" + p.paramID); }
    void visit (juce::AudioParameterInt& p) override { visited.push_back ("int:" + p.paramID); }
    void visit (juce::AudioParameterChoice& p) override { visited.push_back ("choice:" + p.paramID); }

    std::vector<juce::String> visited;
};
} // namespace

TEST (ParameterHolder, BuildHandsParametersToTheProcessorInOrder)
{
    TestProcessor processor;
    juzi::JuceParameterHolder::Builder builder;
    auto& gain = builder.add<juce::AudioParameterFloat> (juce::ParameterID{"gain", 1}, "Gain",
                                                         juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f);
    auto& mode =
        builder.add<juce::AudioParameterChoice> (juce::ParameterID{"mode", 1}, "Mode", juce::StringArray{"A", "B"}, 1);
    const auto holder = std::move (builder).build (processor);

    const auto& parameters = processor.getParameters ();
    ASSERT_EQ (parameters.size (), 2);
    EXPECT_EQ (parameters[0], &gain);
    EXPECT_EQ (parameters[1], &mode);
    EXPECT_EQ (mode.getIndex (), 1);
}

TEST (ParameterHolder, VisitsEveryParameterWithItsConcreteType)
{
    TestProcessor processor;
    juzi::JuceParameterHolder::Builder builder;
    builder.add<juce::AudioParameterBool> (juce::ParameterID{"on", 1}, "On", true);
    builder.add<juce::AudioParameterFloat> (juce::ParameterID{"gain", 1}, "Gain",
                                            juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f);
    builder.add<juce::AudioParameterInt> (juce::ParameterID{"steps", 1}, "Steps", 1, 8, 4);
    builder.add<juce::AudioParameterChoice> (juce::ParameterID{"mode", 1}, "Mode", juce::StringArray{"A", "B"}, 0);
    const auto holder = std::move (builder).build (processor);

    RecordingVisitor visitor;
    holder.accept (visitor);

    EXPECT_EQ (visitor.visited, (std::vector<juce::String>{"bool:on", "float:gain", "int:steps", "choice:mode"}));
}

TEST (ParameterHolder, EmptyHolderVisitsNothing)
{
    const juzi::JuceParameterHolder holder;
    RecordingVisitor visitor;
    holder.accept (visitor);
    EXPECT_TRUE (visitor.visited.empty ());
}
