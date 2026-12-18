#include "PanelControls.h"

namespace
{
constexpr auto dragPixelsForFullTravel = 220;
constexpr auto throwFramesPerMs = 8.0 / 90.0; // A toggle goes end to end in 90 ms.

juce::Point<float> local (const juce::Component& c, juce::Point<float> onPanel)
{
    return onPanel - c.getPosition().toFloat();
}
}

//==============================================================================
PanelKnob::PanelKnob (PanelArt::Library& library, const juce::String& id, const juce::String& resourceId, const juce::String& shadowId, juce::Point<float> centreOnPanel)
    : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox), art (library), resource (resourceId), shadow (shadowId), centre (centreOnPanel)
{
    setComponentID (id);
    setRange (0.0, 1.0);
    setMouseDragSensitivity (dragPixelsForFullTravel);
    setScrollWheelEnabled (true);
    if (const auto* spec = art.control (id); spec != nullptr && spec->hitRadius > 0.0f)
        hitRadius = spec->hitRadius;
    if (const auto* r = art.resource (resource))
    {
        setBounds (juce::Rectangle<float> (r->logicalCell.x, r->logicalCell.y).withCentre (centre).getSmallestIntegerContainer());
        if (r->hitRadius > 0.0f) hitRadius = std::min (hitRadius, r->hitRadius);
    }
}

void PanelKnob::setDetentFrames (std::vector<int> frames)
{
    detentFrames = std::move (frames);
    if (detentFrames.size() > 1)
        setRange (0.0, 1.0, 1.0 / static_cast<double> (detentFrames.size() - 1));
}

int PanelKnob::currentFrame() const
{
    const auto dial = juce::jlimit (0.0, 1.0, getValue());
    if (detentFrames.size() > 1)
        return detentFrames[static_cast<std::size_t> (juce::roundToInt (dial * static_cast<double> (detentFrames.size() - 1)))];
    return juce::roundToInt (dial * 128.0);
}

bool PanelKnob::hitTest (int x, int y)
{
    return juce::Point<float> (static_cast<float> (x), static_cast<float> (y)).getDistanceFrom (local (*this, centre)) <= hitRadius;
}

void PanelKnob::paint (juce::Graphics& g)
{
    const auto frame = currentFrame();
    if (shadow.isNotEmpty())
    {
        // A single-cell shadow (the main knob's) is used for every frame.
        const auto* s = art.resource (shadow);
        art.draw (g, shadow, s != nullptr && s->frameCount > 1 ? frame : 0, local (*this, centre));
    }
    art.draw (g, resource, frame, local (*this, centre));
}

//==============================================================================
DialAttachment::DialAttachment (juce::RangedAudioParameter& parameter, PanelKnob& knobToUse, Mapping mapping, Inverse inverse)
    : knob (knobToUse), toValue (std::move (mapping)), toDial (std::move (inverse)),
      attachment (parameter, [this] (float value) { setDial (value); })
{
    knob.setDoubleClickReturnValue (true, toDial (parameter.convertFrom0to1 (parameter.getDefaultValue())));
    knob.addListener (this);
    attachment.sendInitialUpdate();
}

DialAttachment::~DialAttachment()
{
    knob.removeListener (this);
}

void DialAttachment::setDial (float value)
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    knob.setValue (toDial (value), juce::dontSendNotification);
    knob.repaint();
}

void DialAttachment::sliderValueChanged (juce::Slider*)
{
    if (updating) return;
    const auto value = toValue (knob.getValue());
    if (knob.isMouseButtonDown())
        attachment.setValueAsPartOfGesture (value);
    else
        attachment.setValueAsCompleteGesture (value);
    knob.repaint();
}

void DialAttachment::sliderDragStarted (juce::Slider*) { attachment.beginGesture(); }
void DialAttachment::sliderDragEnded (juce::Slider*) { attachment.endGesture(); }

std::unique_ptr<DialAttachment> DialAttachment::forScale (juce::RangedAudioParameter& parameter, PanelKnob& knob, const PanelArt::ControlSpec& spec,
    std::function<float (float printed)> display)
{
    // A choice: one detent per choice, at the printed positions.
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&parameter))
    {
        const auto count = choice->choices.size();
        std::vector<int> frames;
        for (int i = 0; i < count; ++i)
            frames.push_back (static_cast<std::size_t> (i) < spec.scale.size() && spec.scale[static_cast<std::size_t> (i)].frame >= 0
                                  ? spec.scale[static_cast<std::size_t> (i)].frame
                                  : juce::roundToInt (128.0 * i / std::max (1, count - 1)));
        knob.setDetentFrames (frames);
        const auto last = static_cast<double> (std::max (1, count - 1));
        return std::make_unique<DialAttachment> (parameter, knob,
            [last] (double dial) { return static_cast<float> (juce::roundToInt (dial * last)); },
            [last] (float value) { return static_cast<double> (value) / last; });
    }

    // A printed numeric scale: (value, dial) pairs in dial order.
    std::vector<std::pair<double, double>> points;
    for (const auto& p : spec.scale)
        if (p.value.isInt() || p.value.isDouble() || p.value.isInt64())
        {
            const auto printed = static_cast<float> (static_cast<double> (p.value));
            points.emplace_back (static_cast<double> (display ? display (printed) : printed), (p.degrees + 135.0) / 270.0);
        }
    if (points.size() < 2)
    {
        // Nothing printed (a trim) or words only (AIR's OFF to 100%): the whole range.
        return std::make_unique<DialAttachment> (parameter, knob,
            [&parameter] (double dial) { return parameter.convertFrom0to1 (static_cast<float> (dial)); },
            [&parameter] (float value) { return static_cast<double> (parameter.convertTo0to1 (value)); });
    }
    std::sort (points.begin(), points.end(), [] (const auto& a, const auto& b) { return a.second < b.second; });
    auto low = points.front().first, high = points.back().first;
    if (low > high) std::swap (low, high);
    const auto logarithmic = low > 0.0 && high / low >= 10.0;
    const auto toLine = [logarithmic] (double v) { return logarithmic ? std::log (v) : v; };
    const auto fromLine = [logarithmic] (double v) { return logarithmic ? std::exp (v) : v; };

    const auto valueAt = [points, toLine, fromLine] (double dial)
    {
        dial = juce::jlimit (points.front().second, points.back().second, dial);
        for (std::size_t i = 1; i < points.size(); ++i)
            if (dial <= points[i].second || i == points.size() - 1)
            {
                const auto& [v0, d0] = points[i - 1];
                const auto& [v1, d1] = points[i];
                const auto t = d1 > d0 ? (dial - d0) / (d1 - d0) : 0.0;
                return static_cast<float> (fromLine (toLine (v0) + t * (toLine (v1) - toLine (v0))));
            }
        return static_cast<float> (points.back().first);
    };
    const auto dialAt = [points, toLine] (float valueIn)
    {
        const auto v = toLine (static_cast<double> (valueIn));
        // The values run one way along the dial, up or down (Threshold runs down).
        const auto rising = points.back().first >= points.front().first;
        const auto first = toLine (points.front().first), last = toLine (points.back().first);
        if (rising ? v <= first : v >= first) return points.front().second;
        if (rising ? v >= last : v <= last) return points.back().second;
        for (std::size_t i = 1; i < points.size(); ++i)
        {
            const auto a = toLine (points[i - 1].first), b = toLine (points[i].first);
            if ((v >= std::min (a, b)) && (v <= std::max (a, b)))
            {
                const auto t = juce::exactlyEqual (a, b) ? 0.0 : (v - a) / (b - a);
                return points[i - 1].second + t * (points[i].second - points[i - 1].second);
            }
        }
        return points.back().second;
    };
    return std::make_unique<DialAttachment> (parameter, knob, valueAt, dialAt);
}

//==============================================================================
PanelToggle::PanelToggle (PanelArt::Library& library, const juce::String& id, const juce::String& resourceId, juce::Point<float> centreOnPanel, bool upIsOn)
    : juce::Button (id), art (library), resource (resourceId), centre (centreOnPanel), upWhenOn (upIsOn)
{
    setComponentID (id);
    setClickingTogglesState (true);
    if (const auto* r = art.resource (resource))
        setBounds (juce::Rectangle<float> (r->logicalCell.x, r->logicalCell.y).withCentre (centre).getSmallestIntegerContainer());
    snapToState();
}

PanelToggle::~PanelToggle()
{
    stopTimer();
}

int PanelToggle::restingFrame() const noexcept
{
    return getToggleState() == upWhenOn ? 0 : 8;
}

void PanelToggle::snapToState()
{
    stopTimer();
    position = restingFrame();
    repaint();
}

bool PanelToggle::hitTest (int x, int y)
{
    if (const auto* r = art.resource (resource); r != nullptr && ! r->hitRect.isEmpty())
        return r->hitRect.translated (local (*this, centre).x - r->logicalCell.x * 0.5f, local (*this, centre).y - r->logicalCell.y * 0.5f)
            .contains (static_cast<float> (x), static_cast<float> (y));
    return juce::Button::hitTest (x, y);
}

void PanelToggle::paintButton (juce::Graphics& g, bool, bool)
{
    art.draw (g, resource, currentFrame(), local (*this, centre));
}

void PanelToggle::buttonStateChanged()
{
    if (! juce::exactlyEqual (position, static_cast<double> (restingFrame())) && ! isTimerRunning())
    {
        lastTickMs = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (60);
    }
}

void PanelToggle::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto step = (now - lastTickMs) * throwFramesPerMs;
    lastTickMs = now;
    const auto target = static_cast<double> (restingFrame());
    position = position < target ? std::min (position + step, target) : std::max (position - step, target);
    if (juce::exactlyEqual (position, target))
        stopTimer();
    repaint();
}

//==============================================================================
PanelButton::PanelButton (PanelArt::Library& library, const juce::String& id, const juce::String& styleName, juce::Point<float> centreOnPanel)
    : juce::Button (id), art (library), style (styleName), centre (centreOnPanel)
{
    setComponentID (id);
    if (const auto* r = art.resource ("button_" + style + "_off"))
        setBounds (juce::Rectangle<float> (r->logicalCell.x, r->logicalCell.y).withCentre (centre).getSmallestIntegerContainer());
}

void PanelButton::setLit (bool shouldBeLit)
{
    if (lit == shouldBeLit) return;
    lit = shouldBeLit;
    repaint();
}

void PanelButton::addCaption (const PanelArt::Op& op)
{
    captions.push_back (op);
    repaint();
}

void PanelButton::setCaptionText (const juce::String& text)
{
    if (captions.empty() || captions.front().text == text) return;
    captions.front().text = text;
    repaint();
}

void PanelButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto state = lit ? "_on" : highlighted ? "_hover" : "_off";
    art.draw (g, "button_" + style + state, 0, local (*this, centre));
    for (auto caption : captions)
    {
        caption.position = local (*this, caption.position);
        for (auto& p : caption.points) p = local (*this, p);
        if (caption.kind == PanelArt::Op::Kind::text)
            art.drawText (g, caption, lit ? PanelArt::amber : PanelArt::ivory);
        else
            art.drawShape (g, caption);
    }
}

//==============================================================================
VuDisplay::VuDisplay (PanelArt::Library& library, juce::Point<float> centre) : art (library)
{
    setInterceptsMouseClicks (false, false);
    if (const auto* r = art.resource ("vu_housing_on"))
        setBounds (juce::Rectangle<float> (r->logicalCell.x, r->logicalCell.y).withCentre (centre).getSmallestIntegerContainer());
    const auto& meta = art.layout()["vu_print_metadata"];
    if (const auto* values = meta["values"].getArray())
        for (int i = 0; i < values->size(); ++i)
            printScale.emplace_back (static_cast<float> (static_cast<double> ((*values)[i])), static_cast<float> (static_cast<double> (meta["angles"][i])));
    pivot = { static_cast<float> (static_cast<double> (meta["pivot"][0])), static_cast<float> (static_cast<double> (meta["pivot"][1])) };
    restDegrees = degrees = printScale.empty() ? -57.0f : printScale.front().second;
}

void VuDisplay::setReading (float vu)
{
    if (printScale.size() < 2) return;
    auto target = printScale.front().second;
    if (vu >= printScale.back().first)
        target = printScale.back().second + (vu - printScale.back().first) * 4.0f; // Past +3, onto the stop.
    else if (vu > printScale.front().first)
        for (std::size_t i = 1; i < printScale.size(); ++i)
            if (vu <= printScale[i].first)
            {
                const auto& [v0, a0] = printScale[i - 1];
                const auto& [v1, a1] = printScale[i];
                target = a0 + (vu - v0) / (v1 - v0) * (a1 - a0);
                break;
            }
    target = juce::jlimit (restDegrees, printScale.back().second + 5.0f, target);
    if (std::abs (target - degrees) < 0.05f) return;
    degrees = target;
    repaint();
}

void VuDisplay::setLit (bool shouldBeLit)
{
    if (lit == shouldBeLit) return;
    lit = shouldBeLit;
    repaint();
}

void VuDisplay::paint (juce::Graphics& g)
{
    const auto centre = getLocalBounds().toFloat().getCentre();
    art.draw (g, lit ? "vu_housing_on" : "vu_housing_off", 0, centre);
    art.draw (g, "vu_print", 0, centre);
    {
        const juce::Graphics::ScopedSaveState state (g);
        if (const auto* mask = art.resource ("vu_window_mask"))
        {
            const auto density = PanelArt::densityFor (g);
            g.reduceClipRegion (art.image (*mask, density), juce::AffineTransform::scale (1.0f / static_cast<float> (density)));
        }
        g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (degrees - restDegrees), pivot.x, pivot.y));
        art.draw (g, "vu_needle", 0, centre);
    }
    art.draw (g, "vu_glass", 0, centre);
}

//==============================================================================
TubeDisplay::TubeDisplay (PanelArt::Library& library, juce::Point<float> centre) : art (library)
{
    setInterceptsMouseClicks (false, false);
    if (const auto* r = art.resource ("tube_base"))
        setBounds (juce::Rectangle<float> (r->logicalCell.x, r->logicalCell.y).withCentre (centre).getSmallestIntegerContainer());
}

void TubeDisplay::setGlow (float amount)
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (std::abs (amount - glow) < 0.004f) return;
    glow = amount;
    repaint();
}

void TubeDisplay::paint (juce::Graphics& g)
{
    const auto centre = getLocalBounds().toFloat().getCentre();
    art.draw (g, "tube_base", 0, centre);
    art.draw (g, "tube_glow", 0, centre, glow);
}

//==============================================================================
SaturationLed::SaturationLed (PanelArt::Library& library, juce::Point<float> centre) : art (library)
{
    setInterceptsMouseClicks (false, false);
    if (const auto* r = art.resource ("saturation_led_unlit"))
        setBounds (juce::Rectangle<float> (r->logicalCell.x, r->logicalCell.y).withCentre (centre).getSmallestIntegerContainer());
}

void SaturationLed::setHeat (float amount)
{
    amount = juce::jlimit (0.0f, 3.0f, amount);
    if (std::abs (amount - heat) < 0.01f) return;
    heat = amount;
    repaint();
}

void SaturationLed::paint (juce::Graphics& g)
{
    const auto centre = getLocalBounds().toFloat().getCentre();
    art.draw (g, "saturation_led_unlit", 0, centre);
    static const std::array<const char*, 3> colours { "saturation_led_green", "saturation_led_orange", "saturation_led_red" };
    for (std::size_t i = 0; i < colours.size(); ++i)
        art.draw (g, colours[i], 0, centre, juce::jlimit (0.0f, 1.0f, heat - static_cast<float> (i)));
}

//==============================================================================
LedBay::LedBay (PanelArt::Library& library, const std::vector<PanelArt::Op>& ops) : art (library)
{
    setInterceptsMouseClicks (false, false);
    const auto& spec = art.layout()["led_segments"];
    greenBelowDb = static_cast<float> (static_cast<double> (spec["colours"]["green_below_db"]));
    yellowBelowDb = static_cast<float> (static_cast<double> (spec["colours"]["yellow_below_db"]));
    // The printed scale runs -60 at x_start to 0 at its last label, linearly.
    std::vector<float> rows;
    if (const auto* centres = spec["row_centres_y"].getArray())
        for (const auto& y : *centres) rows.push_back (static_cast<float> (static_cast<double> (y)));
    const auto xStart = static_cast<float> (static_cast<double> (spec["x_start"]));
    float xZero = xStart;
    for (const auto& op : art.scene())
        if (op.control == "led_bay" && op.kind == PanelArt::Op::Kind::text && op.text == "0")
            xZero = op.position.x;
    const auto pixelsPerDb = (xZero - xStart) / 60.0f;

    juce::Rectangle<float> area;
    for (const auto& op : ops)
    {
        int row = 0;
        for (std::size_t r = 0; r < rows.size(); ++r)
            if (std::abs (rows[r] - op.position.y) < std::abs (rows[static_cast<std::size_t> (row)] - op.position.y)) row = static_cast<int> (r);
        segments.push_back ({ op.position, -60.0f + (op.position.x - xStart) / pixelsPerDb, row });
        if (const auto* r = art.resource ("meter_segment_unlit"))
        {
            const auto cell = juce::Rectangle<float> (r->logicalCell.x, r->logicalCell.y).withCentre (op.position);
            area = area.isEmpty() ? cell : area.getUnion (cell);
        }
    }
    setBounds (area.getSmallestIntegerContainer());
}

void LedBay::setLevels (std::array<float, 4> dbfs)
{
    std::array<int, 4> before {}, after {};
    for (int r = 0; r < 4; ++r) before[static_cast<std::size_t> (r)] = litSegments (r);
    levels = dbfs;
    for (int r = 0; r < 4; ++r) after[static_cast<std::size_t> (r)] = litSegments (r);
    if (before != after) repaint();
}

int LedBay::litSegments (int row) const noexcept
{
    int lit = 0;
    for (const auto& s : segments)
        if (s.row == row && levels[static_cast<std::size_t> (row)] >= s.db) ++lit;
    return lit;
}

void LedBay::paint (juce::Graphics& g)
{
    for (const auto& s : segments)
    {
        const auto on = levels[static_cast<std::size_t> (s.row)] >= s.db;
        const auto* name = ! on ? "meter_segment_unlit" : s.db < greenBelowDb ? "meter_segment_green" : s.db < yellowBelowDb ? "meter_segment_yellow" : "meter_segment_red";
        art.draw (g, name, 0, local (*this, s.centre));
    }
}
