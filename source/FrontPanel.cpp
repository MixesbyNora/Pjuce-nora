#include "FrontPanel.h"
#include "BaParameters.h"
#include "CompressorParameters.h"
#include <stdexcept>

namespace
{
using PanelArt::Op;

// Controls whose printed legends change with the plugin's state. The rest of the
// legends never change, so they are drawn once and cached.
bool isDynamic (const juce::String& control)
{
    return control.startsWith ("channelName") || control == "stereoLink" || control.startsWith ("meterGr") || control.startsWith ("meterIn")
        || control.startsWith ("meterOut") || control.startsWith ("meterOff");
}

// Controls that draw their own captions and images.
bool ownsCaption (const juce::String& control)
{
    return control == "lfm" || control == "headroom" || control == "inGain" || control == "outGain" || control == "mix" || control == "monitor"
        || control == "oversampling";
}

constexpr auto grForFullGlowDb = 12.0f;
constexpr auto vuTimeConstantSeconds = 0.065; // 99% in 300 ms.
constexpr auto ledFallDbPerSecond = 24.0f;
constexpr auto heatFallPerSecond = 3.0f;
const std::array<const char*, 3> meterSourceNames { "Gr", "In", "Out" };

float toDb (float gain) { return juce::Decibels::gainToDecibels (gain, -100.0f); }
}

//==============================================================================
// Printed legends: dots, scale numbers, names and icons over the controls.
class FrontPanel::Legends : public juce::Component
{
public:
    Legends (PanelArt::Library& library, bool dynamicOnes, std::function<Op (const Op&)> transformToUse = {})
        : art (library), dynamic (dynamicOnes), transform (std::move (transformToUse))
    {
        setInterceptsMouseClicks (false, false);
        setBufferedToImage (! dynamic);
    }

    void paint (juce::Graphics& g) override
    {
        for (const auto& op : art.scene())
        {
            if (op.kind == Op::Kind::image || op.kind == Op::Kind::vu || ownsCaption (op.control) || isDynamic (op.control) != dynamic)
                continue;
            art.drawShape (g, transform ? transform (op) : op);
        }
    }

private:
    PanelArt::Library& art;
    bool dynamic;
    std::function<Op (const Op&)> transform;
};

//==============================================================================
// IN, OUT, LFM, HR and MIX open this under their button: one knob and its value.
class FrontPanel::ValuePopover : public juce::Component
{
public:
    explicit ValuePopover (PanelArt::Library& library) : art (library)
    {
        const auto& spec = art.layout()["popover"];
        const auto at = [&spec] (const char* key, int i) { return static_cast<float> (static_cast<double> (spec[key][i])); };
        origin = { at ("bounds_logical", 0), at ("bounds_logical", 1) };
        setSize (juce::roundToInt (at ("bounds_logical", 2)), juce::roundToInt (at ("bounds_logical", 3)));
        // The layout places it for IN; the same offset serves every button.
        for (const auto& op : art.scene())
            if (op.control == "inGain" && op.kind == Op::Kind::image)
                offsetFromButton = origin.x - op.position.x;
        imageCentre = juce::Point<float> (at ("image_centre", 0), at ("image_centre", 1)) - origin;
        valueCentre = juce::Point<float> (at ("value_centre", 0), at ("value_centre", 1)) - origin;
        titleCentre = { imageCentre.x, 64.0f - origin.y };
        knob = std::make_unique<PanelKnob> (art, "popoverKnob", "knob_secondary", "knob_secondary_shadow",
            juce::Point<float> (at ("knob_centre", 0), at ("knob_centre", 1)) - origin);
        knob->onValueChange = [this] { repaint(); };
        addAndMakeVisible (*knob);
    }

    void open (juce::RangedAudioParameter& parameter, const juce::String& titleText, float buttonCentreX, int canvasWidth)
    {
        attachment.reset();
        current = &parameter;
        title = titleText;
        attachment = DialAttachment::forScale (parameter, *knob, PanelArt::ControlSpec {});
        setTopLeftPosition (juce::jlimit (0, canvasWidth - getWidth(), juce::roundToInt (buttonCentreX + offsetFromButton)), juce::roundToInt (origin.y));
        setVisible (true);
        toFront (false);
        repaint();
    }

    void close()
    {
        setVisible (false);
        attachment.reset();
        current = nullptr;
    }

    juce::RangedAudioParameter* parameter() const noexcept { return current; }
    PanelKnob& getKnob() noexcept { return *knob; }

    void paint (juce::Graphics& g) override
    {
        art.draw (g, "popover_bg", 0, imageCentre);
        Op text;
        text.kind = Op::Kind::text;
        text.text = title;
        text.size = 12.0f;
        text.position = titleCentre;
        art.drawText (g, text, PanelArt::ivory);
        if (current != nullptr)
        {
            text.text = current->getCurrentValueAsText();
            if (const auto unit = current->getLabel(); unit.isNotEmpty())
                text.text << " " << unit;
            text.size = 13.0f;
            text.position = valueCentre;
            art.drawText (g, text, PanelArt::amber);
        }
    }

private:
    PanelArt::Library& art;
    std::unique_ptr<PanelKnob> knob;
    std::unique_ptr<DialAttachment> attachment;
    juce::RangedAudioParameter* current = nullptr;
    juce::String title;
    juce::Point<float> origin, imageCentre, valueCentre, titleCentre;
    float offsetFromButton = -63.0f;
};

//==============================================================================
// The oversampling dropdown's list.
class FrontPanel::OversamplingMenu : public juce::Component
{
public:
    OversamplingMenu (PanelArt::Library& library, std::function<void (int)> onChoose) : art (library), choose (std::move (onChoose))
    {
        const auto& spec = art.layout()["menu"];
        const auto at = [&spec] (const char* key, int i) { return static_cast<float> (static_cast<double> (spec[key][i])); };
        setBounds (juce::roundToInt (at ("bounds_logical", 0)), juce::roundToInt (at ("bounds_logical", 1)),
            juce::roundToInt (at ("bounds_logical", 2)), juce::roundToInt (at ("bounds_logical", 3)));
        rowTop = static_cast<float> (static_cast<double> (spec["row_top"]));
        rowPitch = static_cast<float> (static_cast<double> (spec["row_pitch"]));
        if (const auto* texts = spec["texts"].getArray())
            for (const auto& t : *texts)
            {
                Op op;
                op.kind = Op::Kind::text;
                op.text = t["text"].toString();
                op.size = static_cast<float> (static_cast<double> (t["size"]));
                op.position = { static_cast<float> (static_cast<double> (t["anchor"][0])), static_cast<float> (static_cast<double> (t["anchor"][1])) };
                rows.push_back (op);
            }
        header.kind = Op::Kind::text;
        header.text = spec["header"]["text"].toString();
        header.size = static_cast<float> (static_cast<double> (spec["header"]["size"]));
        header.position = { static_cast<float> (static_cast<double> (spec["header"]["anchor"][0])), static_cast<float> (static_cast<double> (spec["header"]["anchor"][1])) };
    }

    void setSelected (int index) { selected = index; repaint(); }
    juce::String choiceName (int index) const { return juce::isPositiveAndBelow (index, static_cast<int> (rows.size())) ? rows[static_cast<std::size_t> (index)].text : juce::String(); }

    void paint (juce::Graphics& g) override
    {
        art.draw (g, "menu_bg", 0, getLocalBounds().toFloat().getCentre());
        art.drawText (g, header, PanelArt::dim);
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            if (static_cast<int> (i) == hovered)
                art.draw (g, "menu_item_hover", 0, { static_cast<float> (getWidth()) * 0.5f, rows[i].position.y });
            art.drawText (g, rows[i], static_cast<int> (i) == selected ? PanelArt::amber : PanelArt::ivory);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (rowAt (e.position.y)); }
    void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (const auto row = rowAt (e.position.y); row >= 0) choose (row);
    }

private:
    int rowAt (float y) const
    {
        const auto row = static_cast<int> (std::floor ((y - rowTop) / rowPitch));
        return juce::isPositiveAndBelow (row, static_cast<int> (rows.size())) ? row : -1;
    }
    void setHovered (int row)
    {
        if (row == hovered) return;
        hovered = row;
        repaint();
    }

    PanelArt::Library& art;
    std::function<void (int)> choose;
    std::vector<Op> rows;
    Op header;
    float rowTop = 27.0f, rowPitch = 27.0f;
    int hovered = -1, selected = 0;
};

//==============================================================================
FrontPanel::FrontPanel (PluginProcessor& processorToUse) : processor (processorToUse)
{
    setSize (art->canvas().x, art->canvas().y);
    setOpaque (true);

    for (const auto* suffix : { "", "2" })
    {
        const juce::String s (suffix);
        addKnob ("input" + s, "input" + s);
        // Threshold's face reads 0 to 10, and clockwise compresses more.
        addKnob ("threshold" + s, "threshold" + s, [] (float dial) { return -4.0f * dial; });
        addKnob ("attack" + s, "attack" + s);
        addKnob ("release" + s, "release" + s);
        addKnob ("scFilter" + s, s.isEmpty() ? juce::String (CompressorParameters::scFilterId) : juce::String (CompressorParameters::scFilter2Id));
        addKnob ("fbff" + s, "fbff" + s);
        addKnob ("makeup" + s, "makeup" + s);
        addKnob ("calibration" + s, "calibration" + s);
    }
    addKnob ("channelMode", CompressorParameters::channelModeId);
    addKnob ("stereoLink", CompressorParameters::stereoLink.id);
    addKnob ("releaseMod", CompressorParameters::releaseMod.id);
    addKnob ("air", BaParameters::air.id);
    addSettingKnob ("dcThreshold", 0.0);
    addSettingKnob ("compMix", 1.0);
    addSettingKnob ("tubeMix", 1.0);
    addSettingKnob ("xfrmMix", 1.0);

    addParameterToggle ("xfrmOut", BaParameters::xfrmOut.id);
    addParameterToggle ("outputTubeOut", BaParameters::outputTubeOut.id);
    addMeterSwitches (0);
    addMeterSwitches (1);

    for (int ch = 0; ch < 2; ++ch)
    {
        const auto n = juce::String (ch + 1);
        tubes[static_cast<std::size_t> (ch)] = std::make_unique<TubeDisplay> (*art, imageCentre ("tube" + n));
        leds[static_cast<std::size_t> (ch)] = std::make_unique<SaturationLed> (*art, imageCentre ("saturationLed" + n));
        for (const auto& op : art->scene())
            if (op.kind == Op::Kind::vu && op.control == "vu" + n)
                vus[static_cast<std::size_t> (ch)] = std::make_unique<VuDisplay> (*art, op.position);
        addAndMakeVisible (*tubes[static_cast<std::size_t> (ch)]);
        addAndMakeVisible (*leds[static_cast<std::size_t> (ch)]);
        addAndMakeVisible (*vus[static_cast<std::size_t> (ch)]);
    }
    std::vector<Op> segments;
    for (const auto& op : art->scene())
        if (op.control == "led_bay" && op.kind == Op::Kind::image) segments.push_back (op);
    bay = std::make_unique<LedBay> (*art, segments);
    addAndMakeVisible (*bay);

    addTopBar();

    staticLegends = std::make_unique<Legends> (*art, false);
    dynamicLegends = std::make_unique<Legends> (*art, true, [this] (const Op& op) { return transformDynamic (op); });
    for (auto* legends : { staticLegends.get(), dynamicLegends.get() })
    {
        legends->setBounds (getLocalBounds());
        addAndMakeVisible (legends);
    }

    popover = std::make_unique<ValuePopover> (*art);
    addChildComponent (*popover);
    menu = std::make_unique<OversamplingMenu> (*art, [this] (int choice)
    {
        processor.setPanelSetting ("oversampling", choice);
        menu->setVisible (false);
        updateDisplays();
    });
    addChildComponent (*menu);

    // Clicks anywhere else close an open popover or menu.
    addMouseListener (this, true);
    updateDisplays();
    startTimerHz (30);
}

FrontPanel::~FrontPanel()
{
    stopTimer();
    removeMouseListener (this);
}

juce::RangedAudioParameter& FrontPanel::parameter (const juce::String& id) const
{
    for (auto* candidate : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (candidate); ranged != nullptr && ranged->paramID == id)
            return *ranged;
    jassertfalse; // A control names a parameter the plugin doesn't have.
    throw std::invalid_argument ("Unknown parameter: " + id.toStdString());
}

juce::Point<float> FrontPanel::imageCentre (const juce::String& control) const
{
    for (const auto& op : art->scene())
        if (op.control == control && op.kind == Op::Kind::image)
            return op.position;
    jassertfalse;
    return {};
}

void FrontPanel::addKnob (const juce::String& id, const juce::String& parameterId, std::function<float (float)> display)
{
    const auto* spec = art->control (id);
    jassert (spec != nullptr);
    juce::String resource, shadow;
    for (const auto& op : art->scene())
        if (op.control == id && op.kind == Op::Kind::image)
            (op.resource.endsWith ("_shadow") ? shadow : resource) = op.resource;
    auto* knob = knobs.add (new PanelKnob (*art, id, resource, shadow, spec->centre));
    knob->setTitle (spec->label.isNotEmpty() ? spec->label : id);
    addAndMakeVisible (knob);
    dials.add (DialAttachment::forScale (parameter (parameterId), *knob, *spec, std::move (display)).release());
}

void FrontPanel::addSettingKnob (const juce::String& id, double defaultDial)
{
    const auto* spec = art->control (id);
    jassert (spec != nullptr);
    auto* knob = knobs.add (new PanelKnob (*art, id, "knob_secondary", "knob_secondary_shadow", spec->centre));
    knob->setTitle (spec->label);
    knob->setDoubleClickReturnValue (true, defaultDial);
    knob->setValue (static_cast<double> (processor.getPanelSetting (juce::Identifier (id), defaultDial)), juce::dontSendNotification);
    knob->onValueChange = [this, knob, id] { processor.setPanelSetting (juce::Identifier (id), knob->getValue()); };
    addAndMakeVisible (knob);
}

void FrontPanel::addParameterToggle (const juce::String& id, const juce::String& parameterId)
{
    auto* toggle = toggles.add (new PanelToggle (*art, id, "switch_recessed", imageCentre (id), true));
    addAndMakeVisible (toggle);
    toggleAttachments.add (new juce::ButtonParameterAttachment (parameter (parameterId), *toggle));
    toggle->snapToState();
}

void FrontPanel::addMeterSwitches (int channel)
{
    const auto n = juce::String (channel + 1);
    sources[static_cast<std::size_t> (channel)] = juce::jlimit (0, 2, static_cast<int> (processor.getPanelSetting ("meterSource" + n, 0)));
    for (int source = 0; source < 3; ++source)
    {
        auto* toggle = toggles.add (new PanelToggle (*art, "meter" + juce::String (meterSourceNames[static_cast<std::size_t> (source)]) + n, "toggle_mini",
            imageCentre ("meter" + juce::String (meterSourceNames[static_cast<std::size_t> (source)]) + n), true));
        toggle->setClickingTogglesState (false);
        toggle->setToggleState (sources[static_cast<std::size_t> (channel)] == source, juce::dontSendNotification);
        toggle->snapToState();
        toggle->onClick = [this, channel, source] { setMeterSource (channel, source); };
        addAndMakeVisible (toggle);
    }
    // OFF takes the channel's compression out. Its processing isn't built yet; the
    // switch keeps its position in the session.
    auto* off = toggles.add (new PanelToggle (*art, "meterOff" + n, "toggle_mini", imageCentre ("meterOff" + n), true));
    off->setToggleState (static_cast<bool> (processor.getPanelSetting ("compressionOff" + n, false)), juce::dontSendNotification);
    off->snapToState();
    off->onClick = [this, off, n] { processor.setPanelSetting ("compressionOff" + n, off->getToggleState()); };
    addAndMakeVisible (off);
}

void FrontPanel::setMeterSource (int channel, int source)
{
    sources[static_cast<std::size_t> (channel)] = source;
    processor.setPanelSetting ("meterSource" + juce::String (channel + 1), source);
    for (int s = 0; s < 3; ++s)
        if (auto* toggle = findToggle ("meter" + juce::String (meterSourceNames[static_cast<std::size_t> (s)]) + juce::String (channel + 1)))
            toggle->setToggleState (s == source, juce::dontSendNotification);
    dynamicLegends->repaint();
}

int FrontPanel::meterSource (int channel) const
{
    return sources[static_cast<std::size_t> (channel)];
}

PanelButton& FrontPanel::addButton (const juce::String& id, const juce::String& style, juce::Point<float> centre)
{
    auto* button = buttons.add (new PanelButton (*art, id, style, centre));
    addAndMakeVisible (button);
    return *button;
}

void FrontPanel::addTopBar()
{
    const auto captionsOf = [this] (PanelButton& button, const juce::String& control)
    {
        for (const auto& op : art->scene())
            if (op.control == control && op.kind != Op::Kind::image) button.addCaption (op);
    };

    auto& oversampling = addButton ("oversampling", "dropdown", imageCentre ("oversampling"));
    captionsOf (oversampling, "oversampling");
    oversampling.onClick = [this]
    {
        popover->close();
        menu->setSelected (static_cast<int> (processor.getPanelSetting ("oversampling", 0)));
        menu->setVisible (! menu->isVisible());
        menu->toFront (false);
        updateDisplays();
    };

    const auto popoverButton = [this, captionsOf] (const juce::String& id, const juce::String& style, const juce::String& parameterId, const juce::String& title)
    {
        auto& button = addButton (id, style, imageCentre (id));
        captionsOf (button, id);
        button.onClick = [this, &button, parameterId, title] { togglePopover (button, parameterId, title); };
    };
    popoverButton ("lfm", "pill", BaParameters::lfm.id, "LFM");
    popoverButton ("headroom", "pill", BaParameters::headroom.id, "HR");
    popoverButton ("inGain", "pill", BaParameters::inGain.id, "IN");
    popoverButton ("outGain", "pill", BaParameters::outGain.id, "OUT");
    popoverButton ("mix", "pill_wide", BaParameters::mix.id, "MIX");

    // The monitor's four segments, one per choice.
    std::vector<Op> segments, captions;
    for (const auto& op : art->scene())
        if (op.control == "monitor")
            (op.kind == Op::Kind::image ? segments : captions).push_back (op);
    for (std::size_t i = 0; i < segments.size(); ++i)
    {
        auto& segment = addButton ("monitor" + juce::String (static_cast<int> (i)), "segment", segments[i].position);
        if (i < captions.size()) segment.addCaption (captions[i]);
        segment.onClick = [this, i]
        {
            auto& monitor = parameter (BaParameters::monitorId);
            monitor.beginChangeGesture();
            monitor.setValueNotifyingHost (monitor.convertTo0to1 (static_cast<float> (i)));
            monitor.endChangeGesture();
            updateDisplays();
        };
    }

    const auto flip = [this] (const juce::String& parameterId)
    {
        auto& p = parameter (parameterId);
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.getValue() >= 0.5f ? 0.0f : 1.0f);
        p.endChangeGesture();
        updateDisplays();
    };
    addButton ("ioLink", "link", imageCentre ("ioLink")).onClick = [flip] { flip (BaParameters::ioLink.id); };
    addButton ("bypass", "power", imageCentre ("bypass")).onClick = [flip] { flip (BaParameters::bypass.id); };
    addButton ("controlLink", "ctrl_link", imageCentre ("controlLink")).onClick = [flip] { flip (CompressorParameters::controlLinkId); };
}

void FrontPanel::togglePopover (PanelButton& button, const juce::String& parameterId, const juce::String& title)
{
    menu->setVisible (false);
    auto& p = parameter (parameterId);
    if (popover->isVisible() && popover->parameter() == &p)
        popover->close();
    else
        popover->open (p, title, button.getBounds().toFloat().getCentreX(), getWidth());
    updateDisplays();
}

juce::Component* FrontPanel::openPopover() const
{
    return popover->isVisible() ? popover.get() : nullptr;
}

void FrontPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto inside = [&e] (const juce::Component& c) { return &c == e.eventComponent || c.isParentOf (e.eventComponent); };
    const auto onButton = [this, &e] (std::initializer_list<const char*> ids)
    {
        for (const auto* id : ids)
            if (auto* b = findButton (id); b != nullptr && (b == e.eventComponent || b->isParentOf (e.eventComponent))) return true;
        return false;
    };
    if (popover->isVisible() && ! inside (*popover) && ! onButton ({ "lfm", "headroom", "inGain", "outGain", "mix" }))
    {
        popover->close();
        updateDisplays();
    }
    if (menu->isVisible() && ! inside (*menu) && ! onButton ({ "oversampling" }))
    {
        menu->setVisible (false);
        updateDisplays();
    }
}

PanelKnob* FrontPanel::findKnob (const juce::String& id) const
{
    for (auto* k : knobs)
        if (k->getComponentID() == id) return k;
    return nullptr;
}

PanelToggle* FrontPanel::findToggle (const juce::String& id) const
{
    for (auto* t : toggles)
        if (t->getComponentID() == id) return t;
    return nullptr;
}

PanelButton* FrontPanel::findButton (const juce::String& id) const
{
    for (auto* b : buttons)
        if (b->getComponentID() == id) return b;
    return nullptr;
}

juce::String FrontPanel::channelName (int channel) const
{
    return midSide ? (channel == 0 ? "M" : "S") : (channel == 0 ? "L" : "R");
}

PanelArt::Op FrontPanel::transformDynamic (const Op& op) const
{
    auto out = op;
    if (op.control.startsWith ("channelName"))
        out.text = channelName (op.control.getTrailingIntValue() - 1);
    else if (op.control == "stereoLink")
        out.colour = op.kind == Op::Kind::lamp ? (stereoActive ? PanelArt::amber : PanelArt::lampOff) : (stereoActive ? PanelArt::ivory : PanelArt::dim);
    else if (! op.control.startsWith ("meterOff"))
        for (int source = 0; source < 3; ++source)
            if (op.control.startsWith ("meter" + juce::String (meterSourceNames[static_cast<std::size_t> (source)])))
            {
                const auto selected = sources[static_cast<std::size_t> (op.control.getTrailingIntValue() - 1)] == source;
                out.colour = op.kind == Op::Kind::lamp ? (selected ? PanelArt::amber : PanelArt::lampOff) : (selected ? PanelArt::amber : PanelArt::ivory);
            }
    return out;
}

void FrontPanel::updateDisplays()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto dt = lastUpdateMs > 0.0 ? juce::jlimit (0.0, 0.25, (now - lastUpdateMs) * 0.001) : 1.0;
    lastUpdateMs = now;
    const auto value = [this] (const juce::String& id) { auto& p = parameter (id); return p.convertFrom0to1 (p.getValue()); };

    const auto mode = juce::roundToInt (value (CompressorParameters::channelModeId));
    const auto newMidSide = CompressorParameters::isMidSide (mode);
    const auto newStereo = mode % 3 == 2;
    if (newMidSide != midSide || newStereo != stereoActive)
    {
        midSide = newMidSide;
        stereoActive = newStereo;
        dynamicLegends->repaint();
    }

    const auto bypassed = value (BaParameters::bypass.id) >= 0.5f;
    const auto headroom = value (BaParameters::headroom.id);
    const auto peaks = processor.readLevelPeaks();
    const std::array<float, 4> levels { toDb (peaks.inL), toDb (peaks.inR), toDb (peaks.outL), toDb (peaks.outR) };
    for (std::size_t row = 0; row < 4; ++row)
        ledDb[row] = bypassed ? -100.0f : std::max (levels[row], ledDb[row] - ledFallDbPerSecond * static_cast<float> (dt));
    bay->setLevels (ledDb);

    const auto smoothing = static_cast<float> (1.0 - std::exp (-dt / vuTimeConstantSeconds));
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto i = static_cast<std::size_t> (ch);
        const auto gr = bypassed ? 0.0f : processor.getGainReductionDb (ch);
        tubes[i]->setGlow (gr / grForFullGlowDb);
        // VU: GR reads down from 0; IN and OUT read +4 dBu as 0 VU, with Headroom
        // setting where 0 dBu sits (0 dBu = -Headroom dBFS).
        const auto target = sources[i] == 0 ? -gr : levels[i + (sources[i] == 1 ? 0 : 2)] + headroom - 4.0f;
        vuReading[i] += (target - vuReading[i]) * smoothing;
        vus[i]->setReading (bypassed ? -40.0f : vuReading[i]);
        vus[i]->setLit (! bypassed);
        // Saturation LED: how hard the input drives the stages, relative to the
        // 18 dB headroom they were calibrated at. Unlit below -24 dBFS, red from -6.
        const auto drive = levels[i] + (static_cast<float> (BaParameters::calibratedHeadroomDb) - headroom);
        heat[i] = bypassed ? 0.0f : std::max (juce::jlimit (0.0f, 3.0f, (drive + 24.0f) / 6.0f), heat[i] - heatFallPerSecond * static_cast<float> (dt));
        leds[i]->setHeat (heat[i]);
    }

    const auto popoverFor = [this] (const juce::String& id) { return popover->isVisible() && popover->parameter() == &parameter (id); };
    findButton ("lfm")->setLit (popoverFor (BaParameters::lfm.id) || value (BaParameters::lfm.id) > 0.0f);
    findButton ("headroom")->setLit (popoverFor (BaParameters::headroom.id) || std::abs (headroom - BaParameters::headroom.initial) > 0.05f);
    findButton ("inGain")->setLit (popoverFor (BaParameters::inGain.id) || std::abs (value (BaParameters::inGain.id)) > 0.05f);
    findButton ("outGain")->setLit (popoverFor (BaParameters::outGain.id) || std::abs (value (BaParameters::outGain.id)) > 0.05f);
    findButton ("mix")->setLit (popoverFor (BaParameters::mix.id) || value (BaParameters::mix.id) > 0.0f);
    findButton ("ioLink")->setLit (value (BaParameters::ioLink.id) >= 0.5f);
    findButton ("bypass")->setLit (! bypassed);
    findButton ("controlLink")->setLit (value (CompressorParameters::controlLinkId) >= 0.5f);
    const auto monitor = juce::roundToInt (value (BaParameters::monitorId));
    for (int i = 0; i < 4; ++i)
        if (auto* segment = findButton ("monitor" + juce::String (i))) segment->setLit (i == monitor);
    auto* oversampling = findButton ("oversampling");
    oversampling->setLit (menu->isVisible());
    oversampling->setCaptionText (menu->choiceName (juce::jlimit (0, 5, static_cast<int> (processor.getPanelSetting ("oversampling", 0)))));
}

void FrontPanel::paint (juce::Graphics& g)
{
    art->draw (g, "panel_base", 0, getLocalBounds().toFloat().getCentre());
}
