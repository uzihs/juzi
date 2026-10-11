#include "UiDriver.h"

#include <typeinfo>

namespace juzi::test::ui
{

void pumpMessages (int milliseconds)
{
    juce::MessageManager::getInstance ()->runDispatchLoopUntil (milliseconds);
}

std::vector<juce::Button*> findButtonsWithText (juce::Component& root, const juce::String& text)
{
    std::vector<juce::Button*> result;

    for (auto* button : findAll<juce::Button> (root))
        if (button->getButtonText () == text)
            result.push_back (button);

    return result;
}

std::vector<juce::Label*> findLabelsWithText (juce::Component& root, const juce::String& text)
{
    std::vector<juce::Label*> result;

    for (auto* label : findAll<juce::Label> (root))
        if (label->getText () == text)
            result.push_back (label);

    return result;
}

namespace
{
juce::String describe (const juce::Component* component)
{
    if (component == nullptr)
        return "nothing";

    juce::String description (typeid (*component).name ());

    if (auto* button = dynamic_cast<const juce::Button*> (component))
        description << " \"" << button->getButtonText () << "\"";
    else if (auto* label = dynamic_cast<const juce::Label*> (component))
        description << " \"" << label->getText () << "\"";

    return description << " at " << component->getBoundsInParent ().toString ();
}

juce::Component* findHitComponent (juce::Component& component, juce::Point<float> position)
{
    const juce::Point<int> roundedPosition{juce::roundToInt (position.x), juce::roundToInt (position.y)};
    if (!component.getLocalBounds ().contains (roundedPosition) ||
        !component.hitTest (roundedPosition.x, roundedPosition.y))
        return nullptr;

    const auto children = component.getChildren ();
    for (int i = children.size (); --i >= 0;)
    {
        auto* child = children.getUnchecked (i);
        if (!child->isVisible ())
            continue;

        const auto childPosition = child->getLocalPoint (&component, position);
        if (auto* hit = findHitComponent (*child, childPosition))
            return hit;
    }

    return &component;
}
} // namespace

juce::Component* Mouse::componentAt (juce::Component& target, juce::Point<float> localPosition) const
{
    const auto rootPosition = root.getLocalPoint (&target, localPosition);
    return findHitComponent (root, rootPosition);
}

::testing::AssertionResult Mouse::checkReachable (juce::Component& target, juce::Point<float> localPosition) const
{
    if (&target != &root && !root.isParentOf (&target))
        return ::testing::AssertionFailure () << describe (&target) << " is not inside the root component";

    auto* hit = componentAt (target, localPosition);

    if (hit == &target || target.isParentOf (hit))
        return ::testing::AssertionSuccess ();

    return ::testing::AssertionFailure () << "A click at " << localPosition.toString () << " on " << describe (&target)
                                          << " would reach " << describe (hit) << " instead";
}

juce::MouseEvent Mouse::makeEvent (juce::Component& component, juce::Point<float> position, int numClicks,
                                   bool wasDragged) const
{
    return juce::MouseEvent (juce::Desktop::getInstance ().getMainMouseSource (), position,
                             juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                             juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                             juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                             juce::MouseInputSource::defaultTiltY, &component, &component,
                             juce::Time::getCurrentTime (), pressPosition, pressTime, numClicks, wasDragged);
}

::testing::AssertionResult Mouse::press (juce::Component& target, juce::Point<float> localPosition)
{
    release ();

    if (auto result = checkReachable (target, localPosition); !result)
        return result;

    auto* hit = componentAt (target, localPosition);
    pressed = hit;
    pressPosition = hit->getLocalPoint (&target, localPosition);
    pressTime = juce::Time::getCurrentTime ();
    hit->mouseDown (makeEvent (*hit, pressPosition, pressClicks, false));
    return ::testing::AssertionSuccess ();
}

void Mouse::release ()
{
    if (auto* component = pressed.getComponent ())
    {
        pressed = nullptr;
        component->mouseUp (makeEvent (*component, pressPosition, pressClicks, false));
    }

    pressed = nullptr;
}

::testing::AssertionResult Mouse::click (juce::Component& target)
{
    return click (target, target.getLocalBounds ().toFloat ().getCentre ());
}

::testing::AssertionResult Mouse::click (juce::Component& target, juce::Point<float> localPosition)
{
    if (auto result = press (target, localPosition); !result)
        return result;

    release ();
    return ::testing::AssertionSuccess ();
}

::testing::AssertionResult Mouse::doubleClick (juce::Component& target, juce::Point<float> localPosition)
{
    if (auto result = click (target, localPosition); !result)
        return result;

    // The second press of a double-click reports two clicks and is followed by mouseDoubleClick.
    pressClicks = 2;
    auto result = press (target, localPosition);

    if (result)
        if (auto* component = pressed.getComponent ())
            component->mouseDoubleClick (makeEvent (*component, pressPosition, 2, false));

    release ();
    pressClicks = 1;
    return result;
}

::testing::AssertionResult Mouse::drag (juce::Component& target, juce::Point<float> from, juce::Point<float> to,
                                        int steps)
{
    if (auto result = press (target, from); !result)
        return result;

    auto* component = pressed.getComponent ();
    auto position = pressPosition;

    for (int i = 1; i <= steps && component != nullptr; ++i)
    {
        const auto t = static_cast<float> (i) / static_cast<float> (steps);
        position = component->getLocalPoint (&target, from + (to - from) * t);
        component->mouseDrag (makeEvent (*component, position, 1, true));
        component = pressed.getComponent ();
    }

    if (component != nullptr)
        component->mouseUp (makeEvent (*component, position, 1, true));

    pressed = nullptr;
    return ::testing::AssertionSuccess ();
}

juce::Point<float> getSliderGrabPoint (const juce::Slider& slider)
{
    auto bounds = slider.getLocalBounds ().toFloat ();
    const auto boxWidth = static_cast<float> (slider.getTextBoxWidth ());
    const auto boxHeight = static_cast<float> (slider.getTextBoxHeight ());

    switch (slider.getTextBoxPosition ())
    {
    case juce::Slider::TextBoxBelow:
        bounds.removeFromBottom (boxHeight);
        break;
    case juce::Slider::TextBoxAbove:
        bounds.removeFromTop (boxHeight);
        break;
    case juce::Slider::TextBoxLeft:
        bounds.removeFromLeft (boxWidth);
        break;
    case juce::Slider::TextBoxRight:
        bounds.removeFromRight (boxWidth);
        break;
    case juce::Slider::NoTextBox:
        break;
    }

    if (slider.isRotary ())
        return bounds.getCentre ();

    const auto position = static_cast<float> (slider.getPositionOfValue (slider.getValue ()));
    return slider.isHorizontal () ? juce::Point<float>{position, bounds.getCentreY ()}
                                  : juce::Point<float>{bounds.getCentreX (), position};
}

::testing::AssertionResult moveSliderTo (Mouse& mouse, juce::Slider& slider, double targetValue)
{
    const auto grab = getSliderGrabPoint (slider);

    if (slider.isRotary ())
    {
        const auto delta =
            slider.valueToProportionOfLength (targetValue) - slider.valueToProportionOfLength (slider.getValue ());
        const auto pixels = static_cast<float> (delta * slider.getMouseDragSensitivity ());

        switch (slider.getSliderStyle ())
        {
        case juce::Slider::RotaryHorizontalVerticalDrag:
        case juce::Slider::RotaryVerticalDrag:
            return mouse.drag (slider, grab, grab.translated (0.0f, -pixels));
        case juce::Slider::RotaryHorizontalDrag:
            return mouse.drag (slider, grab, grab.translated (pixels, 0.0f));
        case juce::Slider::Rotary:
        case juce::Slider::LinearHorizontal:
        case juce::Slider::LinearVertical:
        case juce::Slider::LinearBar:
        case juce::Slider::LinearBarVertical:
        case juce::Slider::IncDecButtons:
        case juce::Slider::TwoValueHorizontal:
        case juce::Slider::TwoValueVertical:
        case juce::Slider::ThreeValueHorizontal:
        case juce::Slider::ThreeValueVertical:
            break;
        }

        return ::testing::AssertionFailure () << "Unsupported rotary slider style";
    }

    const auto position = static_cast<float> (slider.getPositionOfValue (targetValue));
    const auto point =
        slider.isHorizontal () ? juce::Point<float>{position, grab.y} : juce::Point<float>{grab.x, position};
    return mouse.click (slider, point);
}

juce::Image snapshot (juce::Component& component)
{
    return component.createComponentSnapshot (component.getLocalBounds (), true, 1.0f);
}

int countPixelsNear (const juce::Image& image, juce::Colour colour, int tolerance, juce::Rectangle<int> area)
{
    const auto region = area.getIntersection (image.getBounds ());
    int count = 0;

    for (int y = region.getY (); y < region.getBottom (); ++y)
    {
        for (int x = region.getX (); x < region.getRight (); ++x)
        {
            const auto pixel = image.getPixelAt (x, y);

            if (std::abs (static_cast<int> (pixel.getRed ()) - static_cast<int> (colour.getRed ())) <= tolerance &&
                std::abs (static_cast<int> (pixel.getGreen ()) - static_cast<int> (colour.getGreen ())) <= tolerance &&
                std::abs (static_cast<int> (pixel.getBlue ()) - static_cast<int> (colour.getBlue ())) <= tolerance)
                ++count;
        }
    }

    return count;
}

int countPixelsNear (const juce::Image& image, juce::Colour colour, int tolerance)
{
    return countPixelsNear (image, colour, tolerance, image.getBounds ());
}

} // namespace juzi::test::ui
