#pragma once

#include <gtest/gtest.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace juzi::test::ui
{

// Runs the JUCE message loop for a while, so async updates, timers and modal callbacks run.
void pumpMessages (int milliseconds = 20);

// True when top-level windows (dialogs, pop-up menus) can be created: always on macOS and
// Windows; on Linux only with an X server (e.g. under xvfb-run). Tests that need a real window
// skip themselves otherwise — or fail if JUZI_TEST_REQUIRE_DISPLAY=1 is set.
bool canCreateDesktopWindows ();
bool isDisplayRequired ();

// Depth-first search of root's descendants (root itself is not included).
template <typename ComponentType> std::vector<ComponentType*> findAll (juce::Component& root)
{
    std::vector<ComponentType*> result;

    for (auto* child : root.getChildren ())
    {
        if (auto* match = dynamic_cast<ComponentType*> (child))
            result.push_back (match);

        auto nested = findAll<ComponentType> (*child);
        result.insert (result.end (), nested.begin (), nested.end ());
    }

    return result;
}

std::vector<juce::Button*> findButtonsWithText (juce::Component& root, const juce::String& text);
std::vector<juce::Label*> findLabelsWithText (juce::Component& root, const juce::String& text);

// Simulates a mouse pointer over `root` (normally the plug-in editor). Every gesture is first
// hit-tested like a real pointer — it fails if the target is hidden or covered by another
// component — and then delivered to the component under the pointer, so tests exercise the same
// code paths as a user. Works headless: no window or display is needed.
class Mouse
{
public:
    explicit Mouse (juce::Component& rootComponent) : root (rootComponent) {}

    ::testing::AssertionResult click (juce::Component& target);
    ::testing::AssertionResult click (juce::Component& target, juce::Point<float> localPosition);
    ::testing::AssertionResult doubleClick (juce::Component& target, juce::Point<float> localPosition);
    ::testing::AssertionResult drag (juce::Component& target, juce::Point<float> from, juce::Point<float> to,
                                     int steps = 10);

    // Press-and-hold, e.g. to keep a piano key down; finish with release().
    ::testing::AssertionResult press (juce::Component& target, juce::Point<float> localPosition);
    void release ();

    // The component a real click at this point (in target's coordinates) would reach.
    juce::Component* componentAt (juce::Component& target, juce::Point<float> localPosition) const;

private:
    ::testing::AssertionResult checkReachable (juce::Component& target, juce::Point<float> localPosition) const;
    juce::MouseEvent makeEvent (juce::Component& component, juce::Point<float> position, int numClicks,
                                bool wasDragged) const;

    juce::Component& root;
    juce::Component::SafePointer<juce::Component> pressed;
    juce::Point<float> pressPosition; // relative to `pressed`
    juce::Time pressTime;
    int pressClicks = 1;
};

// Where a user would grab a slider: the knob (rotary) or the track (linear), not the text box.
juce::Point<float> getSliderGrabPoint (const juce::Slider& slider);

// Moves a slider to a value with a real gesture: a vertical drag for rotary knobs, a click on
// the track for linear sliders.
::testing::AssertionResult moveSliderTo (Mouse& mouse, juce::Slider& slider, double targetValue);

juce::Image snapshot (juce::Component& component);

// Number of pixels in `area` whose RGB channels are each within `tolerance` of `colour`.
int countPixelsNear (const juce::Image& image, juce::Colour colour, int tolerance, juce::Rectangle<int> area);
int countPixelsNear (const juce::Image& image, juce::Colour colour, int tolerance);

} // namespace juzi::test::ui
