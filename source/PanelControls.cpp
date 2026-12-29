#include "PanelControls.h"

namespace
{
constexpr auto dragPixelsForFullTravel = 220;
constexpr auto throwFramesPerMs = 8.0 / 90.0; // A toggle goes end to end in 90 ms.

void placeOverPart (juce::Component& c, const PanelArt::Library& art, const juce::String& part, juce::Point<int> origin = {})
{
    if (const auto* p = art.part (part))
        c.setBounds (p->bounds - origin);
}

// How far what holds the component is from its place on the canvas.
juce::Point<int> movedBy (const juce::Component& c, juce::Point<int> origin)
{
    const auto* holder = c.getParentComponent();
    return holder == nullptr || origin.isOrigin() ? juce::Point<int>() : holder->getPosition() - origin;
}
}

//==============================================================================
PanelKnob::PanelKnob (PanelArt::Library& library, const juce::String& id, const juce::String& partId, juce::Point<int> originOnCanvas)
    : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox), art (library), part (partId), origin (originOnCanvas)
{
    setComponentID (id);
    setRange (0.0, 1.0);
    setMouseDragSensitivity (dragPixelsForFullTravel);
    setScrollWheelEnabled (true);
    if (const auto* spec = art.control (id); spec != nullptr && spec->hitRadius > 0.0f)
        hitRadius = spec->hitRadius;
    placeOverPart (*this, art, part, origin);
}

void PanelKnob::setPart (const juce::String& partId)
{
    if (part == partId) return;
    part = partId;
    repaint();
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
    return juce::Point<float> (static_cast<float> (x), static_cast<float> (y)).getDistanceFrom (getLocalBounds().toFloat().getCentre()) <= hitRadius;
}

void PanelKnob::paint (juce::Graphics& g)
{
    art.draw (g, part, currentFrame(), getPosition() + origin, 1.0f, movedBy (*this, origin));
}

//==============================================================================
ValueTag::ValueTag (PanelArt::Library& library) : art (library)
{
    setInterceptsMouseClicks (false, false);
}

void ValueTag::show (PanelKnob& knobToShow, juce::RangedAudioParameter& itsParameter, const juce::var& spec)
{
    knob = &knobToShow;
    parameter = &itsParameter;
    if (const auto now = spec["plate"].toString(); now != plate)
    {
        plate = now;
        textSize = static_cast<float> (static_cast<double> (spec["text_size"]));
        repaint();
    }
    const auto centre = knob->getBounds().toFloat().getCentre().translated (0.0f, -static_cast<float> (static_cast<double> (spec["centre_above"])));
    if (const auto* p = art.part (plate)) setBounds (p->bounds.toFloat().withCentre (centre).toNearestInt());
    movedMs = juce::Time::getMillisecondCounterHiRes();
    setVisible (true);
    update (movedMs);
}

void ValueTag::update (double nowMs)
{
    if (! isVisible() || knob == nullptr) return;
    if (knob->isMouseButtonDown()) movedMs = nowMs;
    if (nowMs - movedMs > lingerMs)
    {
        setVisible (false);
        return;
    }
    if (const auto now = parameter->getCurrentValueAsText(); now != text)
    {
        text = now;
        repaint();
    }
}

void ValueTag::paint (juce::Graphics& g)
{
    const auto* p = art.part (plate);
    if (p == nullptr) return;
    art.draw (g, plate, 0, p->bounds.getPosition());
    PanelArt::Op op;
    op.kind = PanelArt::Op::Kind::text;
    op.text = text;
    op.size = textSize;
    op.position = getLocalBounds().toFloat().getCentre();
    art.drawText (g, op, PanelArt::amber);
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
    if (inGesture) attachment.endGesture(); // Let go of mid-drag.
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
    if (inGesture)
        attachment.setValueAsPartOfGesture (value);
    else
        attachment.setValueAsCompleteGesture (value);
    knob.repaint();
}

void DialAttachment::sliderDragStarted (juce::Slider*)
{
    inGesture = true;
    attachment.beginGesture();
}

void DialAttachment::sliderDragEnded (juce::Slider*)
{
    if (std::exchange (inGesture, false)) attachment.endGesture();
}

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
PanelToggle::PanelToggle (PanelArt::Library& library, const juce::String& id, bool upIsOn)
    : juce::Button (id), art (library), upWhenOn (upIsOn)
{
    setComponentID (id);
    setClickingTogglesState (true);
    placeOverPart (*this, art, id);
    setBounds (getBounds().expanded (10, 0)); // Easier to hit.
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

void PanelToggle::paintButton (juce::Graphics& g, bool, bool)
{
    art.draw (g, getComponentID(), currentFrame(), getPosition());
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
PanelButton::PanelButton (PanelArt::Library& library, const juce::String& id, juce::Point<int> originOnCanvas)
    : juce::Button (id), art (library), origin (originOnCanvas)
{
    setComponentID (id);
    placeOverPart (*this, art, "key_" + id, origin);
}

void PanelButton::setLamp (bool on)
{
    // Off, lit and hovered with the lamp dark, then the same with it on.
    if (firstFrame == (on ? 3 : 0)) return;
    firstFrame = on ? 3 : 0;
    repaint();
}

void PanelButton::setInactive (bool shouldBeInactive)
{
    setEnabled (! shouldBeInactive); // Repaints when it changes.
}

void PanelButton::setLit (bool shouldBeLit)
{
    if (lit == shouldBeLit) return;
    lit = shouldBeLit;
    repaint();
}

void PanelButton::setChoice (int choice, int count)
{
    // Its frames follow the three plain states: each choice off, then lit, then hovered.
    if (firstFrame == count + choice) return;
    firstFrame = count + choice;
    framesPerState = count;
    repaint();
}

void PanelButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto part = "key_" + getComponentID();
    const auto* p = art.part (part);
    if (p == nullptr) return;
    art.draw (g, part, isEnabled() ? firstFrame + framesPerState * (lit ? 1 : highlighted ? 2 : 0) : p->frames.back().number, getPosition() + origin,
        1.0f, movedBy (*this, origin));
}

//==============================================================================
PanelPatch::PanelPatch (PanelArt::Library& library, const juce::String& part, juce::Point<int> originOnCanvas) : art (library), origin (originOnCanvas)
{
    setComponentID (part);
    setInterceptsMouseClicks (false, false);
    placeOverPart (*this, art, part, origin);
}

void PanelPatch::paint (juce::Graphics& g)
{
    art.draw (g, getComponentID(), 0, getPosition() + origin, 1.0f, movedBy (*this, origin));
}

//==============================================================================
PanelMenu::PanelMenu (PanelArt::Library& library, const juce::String& id, Spec specToUse, std::function<void (int)> onChoose)
    : art (library), spec (std::move (specToUse)), choose (std::move (onChoose)), lit (static_cast<std::size_t> (spec.rows.size()), false)
{
    setComponentID (id);
    if (const auto* plate = art.part (spec.plate))
        setBounds (plate->bounds.withPosition (spec.position));
}

void PanelMenu::setSelected (int row)
{
    if (row == selected) return;
    selected = row;
    repaint();
}

void PanelMenu::setLamp (int row, bool on)
{
    if (lit[static_cast<std::size_t> (row)] == on) return;
    lit[static_cast<std::size_t> (row)] = on;
    repaint();
}

juce::Point<float> PanelMenu::rowCentre (int row) const
{
    return { static_cast<float> (getWidth()) * 0.5f, spec.rowTop + spec.rowPitch * static_cast<float> (row) + (spec.rowPitch - 1.0f) * 0.5f };
}

int PanelMenu::rowAt (float y) const
{
    const auto row = static_cast<int> (std::floor ((y - spec.rowTop) / spec.rowPitch));
    return juce::isPositiveAndBelow (row, spec.rows.size()) && ! isHeading (row) ? row : -1;
}

bool PanelMenu::isHeading (int row) const
{
    return std::find (spec.headings.begin(), spec.headings.end(), row) != spec.headings.end();
}

void PanelMenu::setHovered (int row)
{
    if (row == hovered) return;
    hovered = row;
    repaint();
}

void PanelMenu::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (const auto row = rowAt (e.position.y); row >= 0 && getLocalBounds().toFloat().contains (e.position)) choose (row);
}

void PanelMenu::paint (juce::Graphics& g)
{
    const auto* plate = art.part (spec.plate);
    if (plate == nullptr) return;
    const auto origin = plate->bounds.getPosition();
    art.draw (g, spec.plate, 0, origin);
    PanelArt::Op text;
    text.kind = PanelArt::Op::Kind::text;
    text.text = spec.header;
    text.size = 11.0f;
    text.position = { static_cast<float> (getWidth()) * 0.5f, 15.0f };
    art.drawText (g, text, PanelArt::dim);
    for (int row = 0; row < spec.rows.size(); ++row)
    {
        const auto centre = rowCentre (row);
        if (isHeading (row))
        {
            text.text = spec.rows[row];
            text.size = 11.0f;
            text.leftAligned = false;
            text.position = centre.translated (0.0f, 2.0f); // Nearer its own rows.
            art.drawText (g, text, PanelArt::dim);
            continue;
        }
        text.size = 12.0f;
        text.leftAligned = spec.rowsLeft >= 0.0f;
        if (row == hovered)
        {
            g.setColour (PanelArt::ivory.withAlpha (0.09f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (5.0f, 0.0f).withY (centre.y - (spec.rowPitch - 1.0f) * 0.5f).withHeight (spec.rowPitch - 1.0f), 3.0f);
        }
        text.text = spec.rows[row];
        text.position = { text.leftAligned ? spec.rowsLeft : centre.x, centre.y };
        art.drawText (g, text, row == selected ? PanelArt::amber : PanelArt::ivory);
        if (lit[static_cast<std::size_t> (row)] && row < spec.lamps.size())
            art.draw (g, spec.lamps[row], 0, origin);
    }
}

//==============================================================================
VuDisplay::VuDisplay (PanelArt::Library& library, int channel)
    : art (library), darkPart ("vu" + juce::String (channel + 1) + "Dark"), pivot (library.needlePivot (channel)), artPivot (library.needlePivot (0))
{
    setInterceptsMouseClicks (false, false);
    placeOverPart (*this, art, darkPart);
    const auto& meta = art.layout()["vu_print_metadata"];
    if (const auto* values = meta["values"].getArray())
        for (int i = 0; i < values->size(); ++i)
            printScale.emplace_back (static_cast<float> (static_cast<double> ((*values)[i])), static_cast<float> (static_cast<double> (meta["angles"][i])));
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
    if (! lit) art.draw (g, darkPart, 0, getPosition());
    // The case hides the needle's foot.
    constexpr auto hiddenAbovePivot = 3.0f;
    const auto foot = pivot - getPosition().toFloat();
    g.reduceClipRegion (getLocalBounds().withBottom (juce::roundToInt (foot.y - hiddenAbovePivot)));
    g.addTransform (juce::AffineTransform::translation (foot - artPivot).rotated (juce::degreesToRadians (degrees), foot.x, foot.y));
    art.draw (g, "needle", 0, {}, lit ? 1.0f : 0.45f);
}

//==============================================================================
TubeDisplay::TubeDisplay (PanelArt::Library& library, int channel) : art (library), part ("tube" + juce::String (channel + 1))
{
    setInterceptsMouseClicks (false, false);
    placeOverPart (*this, art, part);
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
    // The panel picture has the tube at rest; the frames go from there to full glow.
    const auto* p = art.part (part);
    if (p == nullptr) return;
    const auto position = glow * static_cast<float> (p->frames.size() - 1);
    const auto below = static_cast<int> (position);
    if (below > 0) art.draw (g, part, below, getPosition());
    art.draw (g, part, below + 1, getPosition(), position - static_cast<float> (below));
}

//==============================================================================
SaturationLed::SaturationLed (PanelArt::Library& library, int channel) : art (library), part ("led" + juce::String (channel + 1))
{
    setInterceptsMouseClicks (false, false);
    placeOverPart (*this, art, part);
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
    for (int colour = 0; colour < 3; ++colour)
        art.draw (g, part, colour, getPosition(), juce::jlimit (0.0f, 1.0f, heat - static_cast<float> (colour)));
}

//==============================================================================
LedBay::LedBay (PanelArt::Library& library) : art (library)
{
    setInterceptsMouseClicks (false, false);
    placeOverPart (*this, art, "bars");
    const auto& spec = art.layout()["led_segments"];
    // The printed scale runs -60 at x_start to 0 at its last label, linearly.
    const auto xStart = static_cast<float> (static_cast<double> (spec["x_start"]));
    auto xZero = xStart;
    for (const auto& op : art.scene())
        if (op.control == "led_bay" && op.kind == PanelArt::Op::Kind::text && op.text == "0")
            xZero = op.position.x;
    const auto pixelsPerDb = (xZero - xStart) / 60.0f;
    const auto halfPitch = static_cast<float> (static_cast<double> (spec["pitch_logical"])) * 0.5f;
    for (std::size_t r = 0; r < rows.size(); ++r)
        rows[r].centreY = static_cast<float> (static_cast<double> (spec["row_centres_y"][static_cast<int> (r)]));
    for (const auto& op : art.scene())
        if (op.control == "led_bay" && op.kind == PanelArt::Op::Kind::image)
        {
            auto& row = *std::min_element (rows.begin(), rows.end(), [&op] (const Row& a, const Row& b)
                { return std::abs (a.centreY - op.position.y) < std::abs (b.centreY - op.position.y); });
            row.edges.push_back (op.position.x + halfPitch);
            row.db.push_back (-60.0f + (op.position.x - xStart) / pixelsPerDb);
        }
    for (auto& row : rows)
    {
        std::sort (row.edges.begin(), row.edges.end());
        std::sort (row.db.begin(), row.db.end());
    }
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
    const auto& db = rows[static_cast<std::size_t> (row)].db;
    return static_cast<int> (std::upper_bound (db.begin(), db.end(), levels[static_cast<std::size_t> (row)]) - db.begin());
}

void LedBay::paint (juce::Graphics& g)
{
    constexpr auto halfRow = 5.0f; // The rows are 10 apart.
    const auto origin = getPosition().toFloat();
    for (int r = 0; r < 4; ++r)
        if (const auto lit = litSegments (r); lit > 0)
        {
            const auto& row = rows[static_cast<std::size_t> (r)];
            const juce::Graphics::ScopedSaveState state (g);
            const juce::Rectangle<float> shown { 0.0f, row.centreY - halfRow - origin.y, row.edges[static_cast<std::size_t> (lit - 1)] - origin.x, 2.0f * halfRow };
            g.reduceClipRegion (shown.toNearestInt());
            art.draw (g, "bars", 0, getPosition());
        }
}
