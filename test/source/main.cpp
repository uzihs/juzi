#include <gtest/gtest.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "helpers/UiDriver.h"

namespace
{

// Keeps JUCE's message manager, desktop and fonts alive for the whole run, so processors,
// editors and components behave exactly as they do inside a host. Tests run on the main
// thread, which therefore is the JUCE message thread.
class JuceEnvironment final : public ::testing::Environment
{
public:
    void SetUp() override
    {
        initialiser = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
    }

    void TearDown() override
    {
        juzi::test::ui::pumpMessages();
        initialiser.reset();
    }

private:
    std::unique_ptr<juce::ScopedJuceInitialiser_GUI> initialiser;
};

} // namespace

int main (int argc, char** argv)
{
    ::testing::InitGoogleTest (&argc, argv);
    ::testing::AddGlobalTestEnvironment (new JuceEnvironment());
    return RUN_ALL_TESTS();
}
