#include "FrontPanel.h"
#include "BaParameters.h"
#include "CompressorParameters.h"

namespace
{
using PanelArt::Op;

constexpr auto grForFullGlowDb = 12.0f;
constexpr auto ledFallDbPerSecond = 24.0f;
// Longer than bypass takes to fade (10 ms), with room for the DAW's buffers.
constexpr auto bypassSettlesMs = 150.0;
// Longer than any usual block.
constexpr auto audioStoppedMs = 300.0;
constexpr auto heatFallPerSecond = 3.0f;
constexpr auto insideRow = 3; // In the PANELS menu, under its own heading.
const std::array<const char*, 3> meterSourceNames { "Gr", "In", "Out" };

float toDb (float gain) { return juce::Decibels::gainToDecibels (gain, -100.0f); }
}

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
        if (const auto* key = art.part ("key_inGain"))
            offsetFromButton = origin.x - key->bounds.toFloat().getCentreX();
        valueCentre = juce::Point<float> (at ("value_centre", 0), at ("value_centre", 1)) - origin;
        titleCentre = { at ("knob_centre", 0) - origin.x, 64.0f - origin.y };
        knob = std::make_unique<PanelKnob> (art, "popoverKnob", "plate_knob", origin.toInt());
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
        art.draw (g, "plate_popover", 0, origin.toInt());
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
    juce::Point<float> origin, valueCentre, titleCentre;
    float offsetFromButton = -63.0f;
};

//==============================================================================
namespace
{
PanelMenu::Spec menuSpec (const juce::var& spec, const juce::String& plate, juce::StringArray rows, juce::Point<int> parentOrigin = {})
{
    const auto number = [] (const juce::var& v) { return static_cast<float> (static_cast<double> (v)); };
    PanelMenu::Spec made;
    made.plate = plate;
    const auto& bounds = spec.hasProperty ("bounds") ? spec["bounds"] : spec["bounds_logical"];
    made.position = parentOrigin + juce::Point<float> (number (bounds[0]), number (bounds[1])).roundToInt();
    made.header = spec["header"].isString() ? spec["header"].toString() : spec["header"]["text"].toString();
    made.rows = std::move (rows);
    made.rowTop = number (spec["row_top"]);
    made.rowPitch = number (spec["row_pitch"]);
    if (spec.hasProperty ("rows_left")) made.rowsLeft = number (spec["rows_left"]);
    if (const auto* headings = spec["headings"].getArray())
        for (const auto& row : *headings) made.headings.push_back (static_cast<int> (row));
    if (const auto* lamps = spec["lamps"].getArray())
        for (const auto& lamp : *lamps) made.lamps.add (lamp.toString());
    return made;
}

juce::StringArray rowsOf (const juce::var& spec)
{
    juce::StringArray rows;
    if (const auto* names = spec["rows"].getArray())
        for (const auto& name : *names) rows.add (name.toString());
    else if (const auto* texts = spec["texts"].getArray())
        for (const auto& text : *texts) rows.add (text["text"].toString());
    return rows;
}
}

//==============================================================================
FrontPanel::FrontPanel (PluginProcessor& processorToUse) : processor (processorToUse)
{
    setSize (art->canvas().x, art->canvas().y);
    setOpaque (true);

    // Under the controls, so a knob in the middle of a patch stays on top.
    for (const auto* part : { "lit_channelName1", "lit_channelName2", "lit_stereoLink", "lit_meterGr1", "lit_meterIn1", "lit_meterOut1", "lit_meterGr2", "lit_meterIn2", "lit_meterOut2" })
        addPatch (part);

    for (const auto* suffix : { "", "2" })
    {
        const juce::String s (suffix);
        addKnob ("input" + s, "input" + s);
        // Threshold's face reads 0 to 10, and clockwise compresses more.
        addKnob ("threshold" + s, "threshold" + s, [] (float dial) { return -4.0f * dial; });
        addKnob ("attack" + s, "attack" + s);
        addKnob ("release" + s, "release" + s);
        addFilterKnob (s.isEmpty() ? 0 : 1);
        addKnob ("fbff" + s, "fbff" + s);
        addKnob ("makeup" + s, "makeup" + s);
        addKnob ("calibration" + s, "calibration" + s);
        addKnob ("dcThreshold" + s, "dcThreshold" + s);
        findKnob ("dcThreshold" + s)->setTitle ("DC THRESHOLD"); // Printed DC.
    }
    addKnob ("channelMode", CompressorParameters::channelModeId);
    addKnob ("stereoLink", CompressorParameters::stereoLink.id);
    addKnob ("releaseMod", CompressorParameters::releaseMod.id);
    addKnob ("air", BaParameters::air.id);
    addKnob ("compMix", CompressorParameters::compMix.id);
    addKnob ("tubeDrive", BaParameters::tubeDrive.id);
    addKnob ("xfrmDrive", BaParameters::xfrmDrive.id);

    addParameterToggle ("xfrmOut", BaParameters::xfrmOut.id);
    addParameterToggle ("outputTubeOut", BaParameters::outputTubeOut.id);
    addMeterSwitches (0);
    addMeterSwitches (1);

    for (int ch = 0; ch < 2; ++ch)
    {
        tubes[static_cast<std::size_t> (ch)] = std::make_unique<TubeDisplay> (*art, ch);
        leds[static_cast<std::size_t> (ch)] = std::make_unique<SaturationLed> (*art, ch);
        vus[static_cast<std::size_t> (ch)] = std::make_unique<VuDisplay> (*art, ch);
        addAndMakeVisible (*tubes[static_cast<std::size_t> (ch)]);
        addAndMakeVisible (*leds[static_cast<std::size_t> (ch)]);
        addAndMakeVisible (*vus[static_cast<std::size_t> (ch)]);
    }
    bay = std::make_unique<LedBay> (*art);
    addAndMakeVisible (*bay);
    tallMeters = std::make_unique<TallMeters> (*art);
    addChildComponent (*tallMeters);

    addTopBar();
    inside = std::make_unique<InsidePanel> (*art);
    addChildComponent (*inside);

    valueTag = std::make_unique<ValueTag> (*art);
    addChildComponent (*valueTag);
    for (const auto* id : { "dcThreshold", "dcThreshold2", "calibration", "calibration2" }) addValueTag (id, id);
    popover = std::make_unique<ValuePopover> (*art);
    addChildComponent (*popover);
    const auto& folds = art->layout()["fold_outs"];
    visualizer = std::make_unique<VisualizerPanel> (*art, processor);
    addChildComponent (*visualizer);
    sidechainEq = std::make_unique<SidechainEqPanel> (*art, processor, [this] { toggleMenu (*eqMenu); });
    addChildComponent (*sidechainEq);

    const auto& oversampling = art->layout()["menu"];
    menu = std::make_unique<PanelMenu> (*art, "oversamplingMenu", menuSpec (oversampling, "plate_menu", rowsOf (oversampling)), [this] (int choice)
    {
        processor.setOversampling (choice);
        closeMenus();
    });
    const auto& panels = folds["panels_menu"];
    // Its rows are switches, so it stays open.
    panelsMenu = std::make_unique<PanelMenu> (*art, "panelsMenu", menuSpec (panels, panels["plate"], rowsOf (panels)), [this] (int row)
    {
        if (row == insideRow) return setInsideVisible (! isInsideVisible());
        const auto panel = static_cast<FoldOut> (row);
        setPanelVisible (panel, ! isPanelVisible (panel));
    });
    // It opens upward from the EQ, which moves with the Visualizer.
    const auto& filters = folds["sidechainEq"]["menu"];
    eqMenu = std::make_unique<PanelMenu> (*art, "eqMenu", menuSpec (filters, filters["plate"], rowsOf (filters)), [this] (int position)
    {
        sidechainEq->chooseFilter (position);
        closeMenus();
    });
    eqMenuOffset = eqMenu->getPosition();
    for (auto* m : { menu.get(), panelsMenu.get(), eqMenu.get() }) addChildComponent (m);

    // Clicks anywhere else close an open popover or menu.
    addMouseListener (this, true);
    // What was played while the window was closed is no peak of now.
    processor.readLevelPeaks();
    processor.readGainReductionDb();
    updateDisplays();
    startTimerHz (30);
}

FrontPanel::~FrontPanel()
{
    stopTimer();
    removeMouseListener (this);
    // A slider closed mid-drag never says it was let go.
    for (int ch = 0; ch < 2; ++ch) processor.holdSidechainFilter (ch, false);
}

juce::RangedAudioParameter& FrontPanel::parameter (const juce::String& id) const
{
    return processor.getRangedParameter (id);
}

// Eight positions over two parameters: the seven fixed filters, then USER's own switch.
void FrontPanel::addFilterKnob (int channel)
{
    const juce::String id (channel == 0 ? "scFilter" : "scFilter2");
    const auto* spec = art->control (id);
    jassert (spec != nullptr && spec->scale.size() == static_cast<std::size_t> (SidechainEq::userMode) + 1);
    auto* knob = knobs.add (new PanelKnob (*art, id, id));
    knob->setTitle (spec->label);
    std::vector<int> frames;
    for (const auto& point : spec->scale) frames.push_back (point.frame);
    knob->setDetentFrames (std::move (frames));
    knob->setDoubleClickReturnValue (true, 0.0);
    knob->setValue (static_cast<double> (processor.getSidechainFilter (channel)) / SidechainEq::userMode, juce::dontSendNotification);
    knob->onDragStart = [this, channel] { processor.holdSidechainFilter (channel, true); };
    knob->onDragEnd = [this, channel] { processor.holdSidechainFilter (channel, false); };
    knob->onValueChange = [this, knob, channel]
    {
        processor.setSidechainFilter (channel, juce::roundToInt (knob->getValue() * SidechainEq::userMode));
    };
    addAndMakeVisible (knob);
    filterKnobs[static_cast<std::size_t> (channel)] = knob;
}

//==============================================================================
namespace
{
const std::array<const char*, 2> panelSettings { "visualizerShown", "sidechainEqShown" };
constexpr auto insideSetting = "insideShown", tallMetersSetting = "metersTall";
}

bool FrontPanel::isPanelVisible (FoldOut panel) const
{
    return static_cast<bool> (processor.getPanelSetting (panelSettings[static_cast<std::size_t> (panel)], false));
}

void FrontPanel::setPanelVisible (FoldOut panel, bool shouldShow)
{
    processor.setPanelSetting (panelSettings[static_cast<std::size_t> (panel)], shouldShow);
    updateDisplays();
}

bool FrontPanel::isInsideVisible() const
{
    return static_cast<bool> (processor.getPanelSetting (insideSetting, false));
}

void FrontPanel::setInsideVisible (bool shouldShow)
{
    processor.setPanelSetting (insideSetting, shouldShow);
    updateDisplays();
}

bool FrontPanel::areMetersTall() const
{
    return static_cast<bool> (processor.getPanelSetting (tallMetersSetting, false));
}

void FrontPanel::setMetersTall (bool shouldBeTall)
{
    processor.setPanelSetting (tallMetersSetting, shouldBeTall);
    updateDisplays();
}

void FrontPanel::showInsideOrControls()
{
    const auto showInside = isInsideVisible();
    panelsMenu->setLamp (insideRow, showInside);
    if (showInside == inside->isVisible()) return;
    if (! showInside) inside->closeCard();
    valueTag->setVisible (false);
    inside->setVisible (showInside);
    findButton ("frontPanel")->setVisible (showInside);
    // What it covers needn't be drawn, clicked or read out.
    for (auto* knob : knobs) knob->setVisible (! showInside);
    for (auto* toggle : toggles) toggle->setVisible (! showInside);
    findButton ("controlLink")->setVisible (! showInside);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (auto* display : std::initializer_list<juce::Component*> { tubes[ch].get(), leds[ch].get(), vus[ch].get() })
            display->setVisible (! showInside);
}

void FrontPanel::arrangePanels()
{
    showInsideOrControls();
    const auto showVisualizer = isPanelVisible (FoldOut::visualizer), showEq = isPanelVisible (FoldOut::sidechainEq);
    if (! showEq) eqMenu->setVisible (false);
    visualizer->setVisible (showVisualizer);
    sidechainEq->setVisible (showEq);
    const auto tall = areMetersTall();
    tallMeters->setVisible (tall);
    bay->setVisible (! tall);
    findButton ("meterBay")->setLit (tall);
    auto bottom = art->canvas().y + (tall ? tallMeters->extraHeight() : 0);
    for (auto* panel : { static_cast<juce::Component*> (visualizer.get()), static_cast<juce::Component*> (sidechainEq.get()) })
        if (panel->isVisible())
        {
            panel->setTopLeftPosition (0, bottom);
            bottom += panel->getHeight();
        }
    eqMenu->setTopLeftPosition (sidechainEq->getPosition() + eqMenuOffset);
    panelsMenu->setLamp (0, showVisualizer);
    panelsMenu->setLamp (1, showEq);
    setSize (art->canvas().x, bottom);
}

void FrontPanel::toggleMenu (PanelMenu& wanted)
{
    const auto open = ! wanted.isVisible();
    popover->close();
    for (auto* m : { menu.get(), panelsMenu.get(), eqMenu.get() }) m->setVisible (open && m == &wanted);
    menu->setSelected (processor.getOversampling());
    eqMenu->setSelected (sidechainEq->filterPosition());
    wanted.toFront (false);
    updateDisplays();
}

void FrontPanel::closeMenus()
{
    for (auto* m : { menu.get(), panelsMenu.get(), eqMenu.get() }) m->setVisible (false);
    updateDisplays();
}

void FrontPanel::addKnob (const juce::String& id, const juce::String& parameterId, std::function<float (float)> display)
{
    const auto* spec = art->control (id);
    jassert (spec != nullptr);
    auto* knob = knobs.add (new PanelKnob (*art, id, id));
    knob->setTitle (spec->label.isNotEmpty() ? spec->label : id);
    addAndMakeVisible (knob);
    dials.add (DialAttachment::forScale (parameter (parameterId), *knob, *spec, std::move (display)).release());
}

void FrontPanel::addValueTag (const juce::String& id, const juce::String& parameterId)
{
    auto* knob = findKnob (id);
    jassert (knob != nullptr);
    // Only the user's own moves call these; automation and the control link don't.
    const auto spec = art->layout()["value_tag"]["on"][juce::Identifier (id.trimCharactersAtEnd ("2"))];
    jassert (spec.isObject());
    const auto show = [this, knob, spec, &p = parameter (parameterId)] { valueTag->show (*knob, p, spec); };
    knob->onDragStart = show;
    knob->onValueChange = show;
}

void FrontPanel::addParameterToggle (const juce::String& id, const juce::String& parameterId)
{
    auto* toggle = toggles.add (new PanelToggle (*art, id, true));
    addAndMakeVisible (toggle);
    toggleAttachments.add (new juce::ButtonParameterAttachment (parameter (parameterId), *toggle));
    toggle->snapToState();
}

void FrontPanel::addMeterSwitches (int channel)
{
    const auto n = juce::String (channel + 1);
    sources[static_cast<std::size_t> (channel)] = savedMeterSource (channel);
    for (int source = 0; source < 3; ++source)
    {
        auto* toggle = toggles.add (new PanelToggle (*art, "meter" + juce::String (meterSourceNames[static_cast<std::size_t> (source)]) + n, true));
        showPatch ("lit_" + toggle->getComponentID(), sources[static_cast<std::size_t> (channel)] == source);
        toggle->setClickingTogglesState (false);
        toggle->setToggleable (true); // For screen readers.
        toggle->setToggleState (sources[static_cast<std::size_t> (channel)] == source, juce::dontSendNotification);
        toggle->snapToState();
        toggle->onClick = [this, channel, source]
        {
            for (int ch = 0; ch < 2; ++ch)
                if (ch == channel || isControlLinked()) setMeterSource (ch, source);
        };
        addAndMakeVisible (toggle);
    }
    // OFF takes the channel's compression out, whichever view the meter shows. Only a click moves
    // both: a session or automation with one channel OFF stays as it is, linked or not.
    auto* off = toggles.add (new PanelToggle (*art, "meterOff" + n, true));
    addAndMakeVisible (off);
    off->setClickingTogglesState (false);
    off->setToggleable (true);
    auto& compressionOff = parameter (CompressorParameters::compressionOff[static_cast<std::size_t> (channel)].first);
    offAttachments.push_back (std::make_unique<juce::ParameterAttachment> (compressionOff,
        [off] (float value) { off->setToggleState (value >= 0.5f, juce::dontSendNotification); }));
    offAttachments.back()->sendInitialUpdate();
    off->onClick = [this, channel, &compressionOff]
    {
        const auto value = compressionOff.getValue() >= 0.5f ? 0.0f : 1.0f;
        for (std::size_t ch = 0; ch < 2; ++ch)
            if (static_cast<int> (ch) == channel || isControlLinked()) offAttachments[ch]->setValueAsCompleteGesture (value);
    };
    off->snapToState();
}

int FrontPanel::savedMeterSource (int channel) const
{
    return juce::jlimit (0, 2, static_cast<int> (processor.getPanelSetting ("meterSource" + juce::String (channel + 1), 0)));
}

bool FrontPanel::isControlLinked() const
{
    return parameter (CompressorParameters::controlLinkId).getValue() >= 0.5f;
}

void FrontPanel::setMeterSource (int channel, int source)
{
    sources[static_cast<std::size_t> (channel)] = source;
    processor.setPanelSetting ("meterSource" + juce::String (channel + 1), source);
    for (int s = 0; s < 3; ++s)
        if (auto* toggle = findToggle ("meter" + juce::String (meterSourceNames[static_cast<std::size_t> (s)]) + juce::String (channel + 1)))
        {
            toggle->setToggleState (s == source, juce::dontSendNotification);
            showPatch ("lit_" + toggle->getComponentID(), s == source);
        }
}

int FrontPanel::meterSource (int channel) const
{
    return sources[static_cast<std::size_t> (channel)];
}

PanelPatch& FrontPanel::addPatch (const juce::String& part)
{
    auto* patch = patches.add (new PanelPatch (*art, part));
    addChildComponent (patch);
    return *patch;
}

PanelPatch* FrontPanel::findPatch (const juce::String& part) const
{
    for (auto* p : patches)
        if (p->getComponentID() == part) return p;
    return nullptr;
}

void FrontPanel::showPatch (const juce::String& part, bool shouldShow)
{
    if (auto* patch = findPatch (part)) patch->setVisible (shouldShow);
}

PanelButton& FrontPanel::addButton (const juce::String& id)
{
    auto* button = buttons.add (new PanelButton (*art, id));
    addAndMakeVisible (button);
    return *button;
}

void FrontPanel::addTopBar()
{
    addButton ("panels").onClick = [this] { toggleMenu (*panelsMenu); };
    addButton ("oversampling").onClick = [this] { toggleMenu (*menu); };
    auto& back = addButton ("frontPanel"); // Only while the inside is on show.
    back.setTitle ("Front panel");
    back.onClick = [this] { setInsideVisible (false); };
    back.setVisible (false);

    const auto popoverButton = [this] (const juce::String& id, const juce::String& parameterId, const juce::String& title)
    {
        auto& button = addButton (id);
        button.onClick = [this, &button, parameterId, title] { togglePopover (button, parameterId, title); };
    };
    popoverButton ("lfm", BaParameters::lfm.id, "LFM");
    popoverButton ("headroom", BaParameters::headroom.id, "HR");
    popoverButton ("inGain", BaParameters::inGain.id, "IN");
    popoverButton ("outGain", BaParameters::outGain.id, "OUT");
    popoverButton ("mix", BaParameters::mix.id, "MIX");

    // The monitor's four segments, one per choice.
    for (int i = 0; i < 4; ++i)
        addButton ("monitor" + juce::String (i)).onClick = [this, i]
        {
            auto& monitor = parameter (BaParameters::monitorId);
            monitor.beginChangeGesture();
            monitor.setValueNotifyingHost (monitor.convertTo0to1 (static_cast<float> (i)));
            monitor.endChangeGesture();
            updateDisplays();
        };

    const auto flip = [this] (const juce::String& parameterId)
    {
        auto& p = parameter (parameterId);
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.getValue() >= 0.5f ? 0.0f : 1.0f);
        p.endChangeGesture();
        updateDisplays();
    };
    addButton ("ioLink").onClick = [flip] { flip (BaParameters::ioLink.id); };
    addButton ("bypass").onClick = [flip] { flip (BaParameters::bypass.id); };
    addButton ("controlLink").onClick = [flip] { flip (CompressorParameters::controlLinkId); };
    auto& more = addButton ("meterBay");
    more.setTitle ("More meters");
    more.onClick = [this] { setMetersTall (! areMetersTall()); };
}

void FrontPanel::togglePopover (PanelButton& button, const juce::String& parameterId, const juce::String& title)
{
    closeMenus();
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
    const auto within = [&e] (const juce::Component& c) { return &c == e.eventComponent || c.isParentOf (e.eventComponent); };
    const auto onButton = [this, &e] (std::initializer_list<const char*> ids)
    {
        for (const auto* id : ids)
            if (auto* b = findButton (id); b != nullptr && (b == e.eventComponent || b->isParentOf (e.eventComponent))) return true;
        return false;
    };
    if (popover->isVisible() && ! within (*popover) && ! onButton ({ "lfm", "headroom", "inGain", "outGain", "mix" }))
    {
        popover->close();
        updateDisplays();
    }
    const auto closesOutside = [&] (PanelMenu& m, const juce::Component* key)
    {
        if (m.isVisible() && ! within (m) && key != e.eventComponent) closeMenus();
    };
    closesOutside (*menu, findButton ("oversampling"));
    closesOutside (*panelsMenu, findButton ("panels"));
    closesOutside (*eqMenu, sidechainEq->findKey ("eqMode"));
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

void FrontPanel::updateDisplays()
{
    arrangePanels();
    if (visualizer->isVisible()) visualizer->update();
    if (sidechainEq->isVisible()) sidechainEq->update();
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& knob = *filterKnobs[static_cast<std::size_t> (ch)];
        const auto dial = static_cast<double> (processor.getSidechainFilter (ch)) / SidechainEq::userMode;
        if (! juce::approximatelyEqual (knob.getValue(), dial))
        {
            knob.setValue (dial, juce::dontSendNotification);
            knob.repaint();
        }
    }
    // A session may have loaded.
    for (int ch = 0; ch < 2; ++ch)
        if (const auto saved = savedMeterSource (ch); saved != meterSource (ch)) setMeterSource (ch, saved);
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto dt = lastUpdateMs > 0.0 ? juce::jlimit (0.0, 0.25, (now - lastUpdateMs) * 0.001) : 1.0;
    const auto previousMs = std::exchange (lastUpdateMs, now);
    valueTag->update (now);
    const auto value = [this] (const juce::String& id) { auto& p = parameter (id); return p.convertFrom0to1 (p.getValue()); };

    const auto mode = juce::roundToInt (value (CompressorParameters::channelModeId));
    const auto newMidSide = CompressorParameters::isMidSide (mode);
    const auto newStereo = mode % 3 == 2;
    if (newMidSide != midSide || newStereo != stereoActive)
    {
        midSide = newMidSide;
        stereoActive = newStereo;
        for (const auto* part : { "lit_channelName1", "lit_channelName2" }) showPatch (part, midSide);
        showPatch ("lit_stereoLink", stereoActive);
        findKnob ("stereoLink")->setPart (stereoActive ? "stereoLinkLit" : "stereoLink");
    }

    const auto bypassed = value (BaParameters::bypass.id) >= 0.5f;
    const auto headroom = value (BaParameters::headroom.id);
    const auto peaks = processor.readLevelPeaks();
    const auto saturation = processor.readSaturation();
    const std::array<float, 4> peaksDb { toDb (peaks.inL), toDb (peaks.inR), toDb (peaks.outL), toDb (peaks.outR) };
    // With large buffers, a look may come between two blocks: no news is not silence, unless
    // the audio has stopped.
    if (const auto blocks = processor.getMeteredBlocks(); blocks != blocksSeen || now - lastBlockMs > audioStoppedMs)
    {
        blocksSeen = blocks;
        lastBlockMs = now;
        levelsDb = peaksDb;
    }
    for (std::size_t row = 0; row < 4; ++row)
        ledDb[row] = bypassed ? -100.0f : std::max (levelsDb[row], ledDb[row] - ledFallDbPerSecond * static_cast<float> (dt));
    bay->setLevels (ledDb);
    // The peak numbers stay, so nothing bypassed may reach them: a reading counts only if all of
    // it is from after bypass was switched off and has faded out.
    if (bypassed || wasBypassed) peaksCountFromMs = now + bypassSettlesMs;
    wasBypassed = bypassed;
    const std::array<float, 4> unmetered { -100.0f, -100.0f, -100.0f, -100.0f };
    const auto deepest = processor.readGainReductionDb();
    const auto reduction = bypassed ? std::array<float, 2> {} : deepest;
    tallMeters->update (ledDb, previousMs < peaksCountFromMs ? unmetered : peaksDb, reduction, midSide, now);

    for (int ch = 0; ch < 2; ++ch)
    {
        const auto i = static_cast<std::size_t> (ch);
        const auto gr = reduction[i];
        tubes[i]->setGlow (gr / grForFullGlowDb);
        // VU: GR reads down from 0; IN and OUT read +4 dBu as 0 VU, with Headroom
        // setting where 0 dBu sits (0 dBu = -Headroom dBFS).
        const auto target = sources[i] == 0 ? -gr : levelsDb[i + (sources[i] == 1 ? 0 : 2)] + headroom - 4.0f;
        const auto reading = needles[i].update (target, sources[i] == 0, dt);
        vus[i]->setReading (bypassed ? VuNeedle::lowest : reading);
        vus[i]->setLit (! bypassed);
        // Saturation LED: how much this channel's tubes and transformers distort.
        heat[i] = bypassed ? 0.0f : std::max (Saturation::heatFor (saturation[i]), heat[i] - heatFallPerSecond * static_cast<float> (dt));
        leds[i]->setHeat (heat[i]);
    }

    if (inside->isVisible())
        inside->update ({ { tubes[0]->getGlow(), tubes[1]->getGlow() }, midSide, value (BaParameters::outputTubeOut.id) >= 0.5f, value (BaParameters::xfrmOut.id) >= 0.5f,
            juce::roundToInt (processor.getUnitVoicing().readAudio().voicing[UnitVoicing::unitNumber]) });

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
    oversampling->setChoice (processor.getOversampling(), OversamplingChoice::count);
    findButton ("panels")->setLit (panelsMenu->isVisible());
    sidechainEq->setMenuOpen (eqMenu->isVisible());
}

void FrontPanel::paint (juce::Graphics& g)
{
    // The fold-outs can end between two pixels; this is what shows through there.
    g.fillAll (juce::Colour (0xff141312));
    // The inside view's picture covers most of this one, and its tubes redraw often.
    for (const auto* cover : std::initializer_list<const juce::Component*> { inside.get(), tallMeters.get() })
        if (cover->isVisible()) g.excludeClipRegion (cover->getBounds().reduced (2));
    art->drawPicture (g, "base", {}, background);
}
