#include "AtlasControls.h"

namespace
{
constexpr auto dragPixelsForFullTravel = 220;
constexpr auto throwFramesPerMs = 8.0 / 90.0; // End to end in 90 ms.
constexpr auto switchCellX = -5, switchCellY = 3; // The 64 px cell is wider than the 54 px control; its art is not.
}

AtlasKnob::AtlasKnob (AtlasArt::Control control, const juce::String& label)
    : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox), art (control), labelText (label),
      // The art's outer radius: the secondary body is smaller than its cell.
      hitRadius (control == AtlasArt::Control::mainKnob ? 42.0f : 33.0f)
{
    setTitle (label);
    setMouseDragSensitivity (dragPixelsForFullTravel);
    setRepaintsOnMouseActivity (true);
}

int AtlasKnob::currentFrame()
{
    return AtlasArt::frameForProportion (valueToProportionOfLength (getValue()), AtlasArt::knobLayout.frameCount);
}

bool AtlasKnob::hitTest (int x, int y)
{
    const auto centre = static_cast<float> (cellHeight) * 0.5f;
    return juce::Point<float> (static_cast<float> (x), static_cast<float> (y)).getDistanceFrom ({ centre, centre }) <= hitRadius;
}

void AtlasKnob::paint (juce::Graphics& graphics)
{
    library->draw (graphics, art, currentFrame());
    graphics.setColour (juce::Colour (panelTextColour));
    graphics.setFont (juce::FontOptions (11.0f));
    const auto text = isMouseOverOrDragging() ? getTextFromValue (getValue()) : labelText;
    graphics.drawText (text, getLocalBounds().removeFromBottom (labelHeight), juce::Justification::centred);
}

AtlasSwitch::AtlasSwitch (const juce::String& label, const juce::String& upText, const juce::String& downText, bool upIsOn)
    : juce::Button (label), labelText (label), upLabel (upText), downLabel (downText), upMeansOn (upIsOn)
{
    setTitle (label);
    setClickingTogglesState (true);
    snapToState();
}

AtlasSwitch::~AtlasSwitch()
{
    stopTimer();
}

int AtlasSwitch::restingFrame() const noexcept
{
    return getToggleState() == upMeansOn ? AtlasArt::switchUpFrame : AtlasArt::switchDownFrame;
}

void AtlasSwitch::snapToState()
{
    stopTimer();
    leverPosition = restingFrame();
    repaint();
}

bool AtlasSwitch::hitTest (int x, int y)
{
    // The slot and lever, from the manifest's suggested rectangle.
    return juce::Rectangle<int> (18 + switchCellX, 6 + switchCellY, 28, 52).contains (x, y);
}

void AtlasSwitch::paintButton (juce::Graphics& graphics, bool, bool)
{
    {
        const juce::Graphics::ScopedSaveState state (graphics);
        graphics.addTransform (juce::AffineTransform::translation (static_cast<float> (switchCellX), static_cast<float> (switchCellY)));
        library->draw (graphics, AtlasArt::Control::recessedSwitch, currentFrame());
    }
    graphics.setColour (juce::Colour (panelTextColour));
    graphics.setFont (juce::FontOptions (9.0f));
    graphics.drawText (upLabel, 0, 0, width, 11, juce::Justification::centred);
    graphics.drawText (downLabel, 0, 60, width, 11, juce::Justification::centred);
    graphics.setFont (juce::FontOptions (10.0f));
    graphics.drawText (labelText, 0, 72, width, 14, juce::Justification::centred);
}

void AtlasSwitch::buttonStateChanged()
{
    if (! juce::exactlyEqual (leverPosition, static_cast<double> (restingFrame())) && ! isTimerRunning())
    {
        lastTickMs = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (60);
    }
}

void AtlasSwitch::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto step = (now - lastTickMs) * throwFramesPerMs;
    lastTickMs = now;
    const auto target = static_cast<double> (restingFrame());
    leverPosition = leverPosition < target ? std::min (leverPosition + step, target) : std::max (leverPosition - step, target);
    if (juce::exactlyEqual (leverPosition, target))
        stopTimer();
    repaint();
}
