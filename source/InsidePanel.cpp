#include "InsidePanel.h"

namespace
{
float number (const juce::var& v) { return static_cast<float> (static_cast<double> (v)); }

PanelArt::Op textAt (const juce::var& anchor, const juce::var& size)
{
    PanelArt::Op op;
    op.kind = PanelArt::Op::Kind::text;
    op.position = { number (anchor[0]), number (anchor[1]) };
    op.size = number (size);
    return op;
}
}

//==============================================================================
// A picture over the chassis. Its frames either replace one another, or, for a tube's
// light, each adds to those before it.
class InsidePanel::Layer : public juce::Component
{
public:
    Layer (PanelArt::Library& library, const juce::String& partId, juce::Point<int> origin) : art (library)
    {
        setComponentID (partId);
        setInterceptsMouseClicks (false, false);
        if (const auto* p = art.part (partId)) setBounds (p->bounds - origin);
    }

    void show (int newFrame)
    {
        setVisible (newFrame >= 0);
        if (frame == newFrame) return;
        frame = newFrame;
        repaint();
    }

    void setLight (float amount)
    {
        amount = juce::jlimit (0.0f, 1.0f, amount);
        setVisible (amount > 0.0f);
        // Steps too small to see aren't worth a redraw, but it does come to rest.
        if (std::abs (amount - light) < (juce::exactlyEqual (amount, 0.0f) || juce::exactlyEqual (amount, 1.0f) ? 1.0e-6f : 0.004f)) return;
        light = amount;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto* p = art.part (getComponentID());
        if (p == nullptr) return;
        if (frame >= 0) return art.draw (g, p->id, frame, p->bounds.getPosition());
        const auto reached = light * static_cast<float> (p->frames.size());
        for (std::size_t i = 0; i < p->frames.size(); ++i)
            art.draw (g, p->id, p->frames[i].number, p->bounds.getPosition(), juce::jlimit (0.0f, 1.0f, reached - static_cast<float> (i)));
    }

private:
    PanelArt::Library& art;
    int frame = -1;
    float light = 0.0f;
};

//==============================================================================
// The number on the UNIT No. plate.
class InsidePanel::Serial : public juce::Component
{
public:
    Serial (PanelArt::Library& library, juce::Point<int> origin) : art (library), spec (art.layout()["inside"]["serial"])
    {
        setComponentID ("serial");
        setInterceptsMouseClicks (false, false);
        const auto op = textAt (spec["anchor"], spec["size"]);
        setBounds (juce::Rectangle<int> (40, 18).withCentre (op.position.toInt() - origin));
        offset = (origin + getPosition()).toFloat();
    }

    void show (int newNumber)
    {
        if (newNumber == unit) return;
        unit = newNumber;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto op = textAt (spec["anchor"], spec["size"]);
        op.position -= offset;
        op.text = juce::String (unit).paddedLeft ('0', 4);
        art.drawText (g, op, juce::Colour::fromString ("ff" + spec["color"].toString().substring (1)));
    }

private:
    PanelArt::Library& art;
    juce::var spec;
    juce::Point<float> offset;
    int unit = 1;
};

//==============================================================================
// What a part is: its name, the model fitted and what it does.
class InsidePanel::Card : public juce::Component
{
public:
    Card (PanelArt::Library& library, std::function<void()> onClose) : art (library), spec (art.layout()["inside"]["card"]), close (art)
    {
        setComponentID ("partCard");
        const auto& m = spec["margins"];
        margins = { static_cast<int> (m[1]), static_cast<int> (m[0]), static_cast<int> (m[3]), static_cast<int> (m[2]) };
        const auto* plate = art.part ("plate_partCard");
        const auto* model = art.part ("plate_partModel");
        const auto* key = art.part ("plate_partClose");
        if (plate == nullptr || model == nullptr || key == nullptr) return;
        setSize (plate->bounds.getWidth(), plate->bounds.getHeight());
        modelPlace = model->bounds.getPosition() - plate->bounds.getPosition();
        close.setBounds (key->bounds - plate->bounds.getPosition());
        close.onClick = std::move (onClose);
        addAndMakeVisible (close);
    }

    // The plate itself, without its shadow.
    juce::Rectangle<int> plateArea() const { return margins.subtractedFrom (getLocalBounds()); }

    void show (const juce::String& part, bool takenOut, juce::Rectangle<int> beside, juce::Rectangle<int> room)
    {
        const auto& names = *art.layout()["inside"]["parts"].getArray();
        frame = names.indexOf (part);
        const auto& words = art.layout()["inside"]["cards"][juce::Identifier (part)];
        title = words["title"].toString();
        text = words[takenOut ? "out_text" : "text"].toString();
        isOut = takenOut;
        // On the part's right if there is room, else on its left; never over the part.
        const auto plate = plateArea();
        const auto x = beside.getRight() + gap + plate.getWidth() <= room.getRight() ? beside.getRight() + gap : beside.getX() - gap - plate.getWidth();
        const auto y = juce::jlimit (room.getY(), std::max (room.getY(), room.getBottom() - plate.getHeight()), beside.getCentreY() - plate.getHeight() / 2);
        setTopLeftPosition (juce::Point<int> (x, y) - plate.getPosition());
        setVisible (true);
        repaint();
    }

    bool hitTest (int x, int y) override { return plateArea().contains (x, y); }

    void paint (juce::Graphics& g) override
    {
        if (const auto* plate = art.part ("plate_partCard")) art.draw (g, plate->id, 0, plate->bounds.getPosition());
        if (const auto* model = art.part ("plate_partModel"); model != nullptr && ! isOut)
            art.draw (g, model->id, frame, model->bounds.getPosition() - modelPlace);
        const auto write = [&] (const juce::String& words, const juce::var& anchor, const juce::var& size)
        {
            auto op = textAt (anchor, size);
            op.text = words;
            op.leftAligned = true;
            op.position += plateArea().getPosition().toFloat();
            art.drawText (g, op, PanelArt::ivory);
        };
        write (title, spec["title_anchor"], spec["title_size"]);
        write (text, spec["text_anchor"], spec["text_size"]);
    }

private:
    struct CloseKey : juce::Button
    {
        explicit CloseKey (PanelArt::Library& library) : juce::Button ("Close"), art (library) { setComponentID ("partClose"); }
        void paintButton (juce::Graphics& g, bool highlighted, bool) override
        {
            if (const auto* p = art.part ("plate_partClose")) art.draw (g, p->id, highlighted ? 2 : 0, p->bounds.getPosition());
        }
        PanelArt::Library& art;
    };

    static constexpr int gap = 8;
    PanelArt::Library& art;
    juce::var spec;
    CloseKey close;
    juce::BorderSize<int> margins;
    juce::Point<int> modelPlace;
    juce::String title, text;
    int frame = 0;
    bool isOut = false;
};

//==============================================================================
InsidePanel::InsidePanel (PanelArt::Library& library) : art (library)
{
    setComponentID ("inside");
    setTitle ("Parts picker");
    const auto* chassis = art.part ("inside");
    jassert (chassis != nullptr);
    if (chassis == nullptr) return;
    setBounds (chassis->bounds);
    const auto origin = getPosition();
    const auto add = [this, origin] (const juce::String& part)
    {
        auto* layer = layers.add (new Layer (art, part, origin));
        addChildComponent (layer);
        return layer;
    };
    // From the chassis up: the light falls on empty sockets too, and the lines lie on top.
    taken = add ("inside_out");
    serial = std::make_unique<Serial> (art, origin);
    addAndMakeVisible (*serial);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto n = juce::String (ch + 1);
        midSideNames[static_cast<std::size_t> (ch)] = add ("inside_ms" + n);
        glows[static_cast<std::size_t> (ch)] = add ("inside_glow" + n);
    }
    if (const auto* list = art.layout()["inside"]["positions"].getDynamicObject())
        for (const auto& entry : list->getProperties())
        {
            const auto& rect = entry.value["rect"];
            const auto id = entry.name.toString();
            positions.push_back ({ id, entry.value["part"].toString(),
                juce::Rectangle<float> (number (rect[0]), number (rect[1]), number (rect[2]), number (rect[3])).toNearestInt() - origin,
                add ("inside_line_" + id) });
        }
    card = std::make_unique<Card> (art, [this] { closeCard(); });
    addChildComponent (*card);
}

InsidePanel::~InsidePanel() = default;

juce::Component& InsidePanel::getCard() const { return *card; }

void InsidePanel::update (const State& state)
{
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        glows[ch]->setLight (state.glow[ch]);
        midSideNames[ch]->show (state.midSide ? 0 : -1);
    }
    const auto out = (state.outputTubeOut ? 1 : 0) + (state.outputTransformerOut ? 2 : 0);
    taken->show (out == 0 ? -1 : out);
    const auto takenChanged = state.outputTubeOut != shown.outputTubeOut || state.outputTransformerOut != shown.outputTransformerOut;
    serial->show (state.unitNumber);
    shown = state;
    if (takenChanged && selected.isNotEmpty()) openCard (juce::String (selected));
    else if (takenChanged) showLines();
}

const InsidePanel::Position* InsidePanel::find (const juce::String& id) const
{
    for (const auto& p : positions)
        if (p.id == id) return &p;
    return nullptr;
}

juce::Rectangle<int> InsidePanel::areaOf (const juce::String& id) const
{
    const auto* p = find (id);
    return p != nullptr ? p->area : juce::Rectangle<int>();
}

juce::String InsidePanel::positionAt (juce::Point<float> place) const
{
    for (const auto& p : positions)
        if (p.area.toFloat().contains (place)) return p.id;
    return {};
}

void InsidePanel::openCard (const juce::String& id)
{
    const auto* p = find (id);
    if (p == nullptr) return closeCard();
    selected = id;
    card->show (p->part, (p->part == "outputTube" && shown.outputTubeOut) || (p->part == "outputIron" && shown.outputTransformerOut),
        p->area, getLocalBounds().reduced (8, 6));
    showLines();
}

void InsidePanel::closeCard()
{
    selected.clear();
    card->setVisible (false);
    showLines();
}

void InsidePanel::setHovered (const juce::String& id)
{
    if (id == hovered) return;
    hovered = id;
    setMouseCursor (id.isEmpty() ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
    showLines();
}

void InsidePanel::showLines()
{
    // Left and right are the same part, so both light up.
    const auto partOf = [this] (const juce::String& id) { const auto* p = find (id); return p != nullptr ? p->part : juce::String(); };
    const auto open = partOf (selected), under = partOf (hovered);
    for (const auto& p : positions)
    {
        // Without the output transformer its line lights the bare plate: the next two frames.
        const auto first = p.part == "outputIron" && shown.outputTransformerOut ? 2 : 0;
        p.line->show (p.part == open ? first + 1 : p.part == under ? first : -1);
    }
}

void InsidePanel::mouseMove (const juce::MouseEvent& e) { setHovered (positionAt (e.position)); }
void InsidePanel::mouseExit (const juce::MouseEvent&) { setHovered ({}); }

void InsidePanel::mouseDown (const juce::MouseEvent& e)
{
    pressed = e.mods.isPopupMenu() ? juce::String() : positionAt (e.position);
    if (pressed.isEmpty()) closeCard();
}

void InsidePanel::mouseUp (const juce::MouseEvent& e)
{
    const auto from = std::exchange (pressed, {});
    if (from.isEmpty() || positionAt (e.position) != from) return;
    if (from == selected) closeCard();
    else openCard (from);
}

void InsidePanel::paint (juce::Graphics& g)
{
    art.drawPicture (g, "inside", getPosition(), background);
}
