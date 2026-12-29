#include "FoldOutPanels.h"

namespace
{
using PanelArt::Op;
using SidechainEq::Field;

const std::array<Field, 3> knobFields { SidechainEq::frequency, SidechainEq::gain, SidechainEq::q };
const std::array<const char*, 3> knobIds { "eqFreq", "eqGain", "eqQ" };

float number (const juce::var& v) { return static_cast<float> (static_cast<double> (v)); }
juce::Colour colour (const juce::var& v) { return juce::Colour::fromString ("ff" + v.toString().trimCharactersAtStart ("#")); }

// A line with an optional wider, fainter one behind it.
struct Trace
{
    explicit Trace (const juce::var& style)
        : line (colour (style["color"]).withAlpha (number (style["opacity"]))), behind (colour (style["underlay"]).withAlpha (number (style["underlayOpacity"]))),
          width (number (style["width"])), widthBehind (number (style["underlayWidth"])) {}
    void draw (juce::Graphics& g, const juce::Path& path) const
    {
        g.setColour (behind);
        g.strokePath (path, juce::PathStrokeType (widthBehind, juce::PathStrokeType::curved));
        g.setColour (line);
        g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved));
    }
    juce::Colour line, behind;
    float width, widthBehind;
};
}

//==============================================================================
// Scrolling redraws only the newest columns: the traces live in a picture used as a ring,
// one logical pixel per moment, and each paint shows it in two pieces.
class VisualizerPanel::Graph : public juce::Component
{
public:
    // A threshold over the traces: where it is, and whether its channel is compressing.
    struct Threshold
    {
        float db = 0.0f;
        bool shown = false, active = true;
        juce::String label;
        bool operator== (const Threshold& other) const
        {
            return shown == other.shown && active == other.active && label == other.label && std::abs (db - other.db) < 0.005f;
        }
    };

    Graph (const PanelArt::Library& library, const LevelHistory& source)
        : art (library), history (source), thresholdStyle (library.layout()["fold_outs"]["style"]["threshold"]), thresholdLine (thresholdStyle), inputStyle (library.layout()["fold_outs"]["style"]["input"]),
          output (library.layout()["fold_outs"]["style"]["output"]), sidechain (library.layout()["fold_outs"]["style"]["sidechain"]), reduction (library.layout()["fold_outs"]["style"]["reduction"])
    {
        const auto& spec = library.layout()["fold_outs"]["visualizer"]["graph"];
        const auto left = static_cast<int> (spec["oldestX"]), right = static_cast<int> (spec["newestX"]);
        const auto top = static_cast<int> (spec["level0Y"]), bottom = static_cast<int> (spec["levelMinus48Y"]);
        jassert (right - left == LevelHistory::length);
        height = static_cast<float> (bottom - top);
        setBounds (left, top - above, right - left, bottom - top + above + below);
        setInterceptsMouseClicks (false, false);
    }

    void setView (int newView)
    {
        view = newView;
        drawn = 0;
        stale = true;
        repaint();
    }
    // The sidechain's trace, whole or not at all.
    void showSidechain (bool shouldShow)
    {
        if (sidechainShown == shouldShow) return;
        sidechainShown = shouldShow;
        stale = true;
        repaint();
    }
    void update (std::array<Threshold, 2> wanted)
    {
        if (history.count() == drawn && wanted == thresholds) return;
        thresholds = std::move (wanted);
        repaint();
    }
    const std::array<Threshold, 2>& getThresholds() const noexcept { return thresholds; }
    // On the graph; a threshold beyond the scale waits at its edge.
    float thresholdY (const Threshold& t) const { return juce::jlimit (0.0f, height, -t.db / 48.0f * height) + static_cast<float> (above); }

    void paint (juce::Graphics& g) override
    {
        const auto density = PanelArt::densityFor (g);
        const auto columns = getWidth();
        if (strip.getWidth() != columns * density)
        {
            strip = juce::Image (juce::Image::ARGB, columns * density, getHeight() * density, true);
            stale = true;
        }
        const auto now = history.count();
        const auto oldest = now > static_cast<std::uint64_t> (columns) ? now - static_cast<std::uint64_t> (columns) : 0;
        if (stale)
        {
            strip.clear (strip.getBounds());
            drawn = 0;
        }
        if (stale || now != drawn)
            // The last few columns change too: a line to a new moment is wide enough to reach them.
            render (std::max (oldest, drawn > reach ? drawn - reach : 0), now, density);
        drawn = now;
        stale = false;

        const auto split = static_cast<int> (now % static_cast<std::uint64_t> (columns));
        const auto show = [&] (juce::Graphics& to, int from, int count, int x)
        {
            if (count > 0)
                to.drawImage (strip, x, 0, count, getHeight(), from * density, 0, count * density, strip.getHeight());
        };
        if (PanelArt::isPixelForPixel (g))
        {
            g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); // Pixel for pixel.
            show (g, split, columns - split, 0);
            show (g, 0, split, columns - split);
        }
        else
        {
            // Scaled apart, the two pieces would show where they meet.
            if (unrolled.getBounds() != strip.getBounds()) unrolled = juce::Image (juce::Image::ARGB, strip.getWidth(), strip.getHeight(), false);
            unrolled.clear (unrolled.getBounds());
            {
                juce::Graphics whole (unrolled);
                whole.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
                whole.addTransform (juce::AffineTransform::scale (static_cast<float> (density)));
                show (whole, split, columns - split, 0);
                show (whole, 0, split, columns - split);
            }
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageTransformed (unrolled, juce::AffineTransform::scale (1.0f / static_cast<float> (density)));
        }
        for (std::size_t i = 0; i < thresholds.size(); ++i)
            if (thresholds[i].shown) drawThreshold (g, thresholds[i], i == 1);
    }

private:
    void drawThreshold (juce::Graphics& g, const Threshold& t, bool labelAtRight) const
    {
        const auto y = thresholdY (t);
        const auto beyond = t.db > 0.0f || t.db < -48.0f;
        const auto opacity = t.active && ! beyond ? 1.0f : number (thresholdStyle["idleOpacity"]);
        const juce::Line<float> line { 0.0f, y, static_cast<float> (getWidth()), y };
        const std::array dashes { number (thresholdStyle["dash"][0]), number (thresholdStyle["dash"][1]) };
        g.setColour (thresholdLine.behind.withMultipliedAlpha (opacity));
        g.drawLine (line, thresholdLine.widthBehind);
        g.setColour (thresholdLine.line.withMultipliedAlpha (opacity));
        g.drawDashedLine (line, dashes.data(), 2, thresholdLine.width);

        // Its name sits over the line, or under it near the top.
        Op text;
        text.kind = Op::Kind::text;
        text.text = t.label;
        text.size = number (thresholdStyle["label"]);
        const auto width = juce::GlyphArrangement::getStringWidth (art.font (text.size), t.label) + 8.0f;
        const auto box = juce::Rectangle<float> (width, 12.0f).withPosition (labelAtRight ? static_cast<float> (getWidth()) - width - 6.0f : 6.0f, y < 18.0f ? y + 3.0f : y - 15.0f);
        g.setColour (thresholdLine.behind.withAlpha (0.85f * opacity));
        g.fillRoundedRectangle (box, 2.0f);
        text.position = box.getCentre();
        art.drawText (g, text, thresholdLine.line.withMultipliedAlpha (opacity));
    }

    static constexpr int above = 3, below = 1; // Room for the lines' own width.
    static constexpr std::uint64_t reach = 4;  // Columns, to the side.

    void render (std::uint64_t from, std::uint64_t to, int density)
    {
        if (from >= to) return;
        const auto columns = static_cast<std::uint64_t> (getWidth());
        for (auto lap = from / columns; lap <= (to - 1) / columns; ++lap)
        {
            const auto start = lap * columns;
            const auto first = std::max (from, start), last = std::min (to, start + columns);
            const juce::Rectangle<int> area { static_cast<int> (first - start) * density, 0, static_cast<int> (last - first) * density, strip.getHeight() };
            strip.clear (area);
            juce::Graphics g (strip);
            g.reduceClipRegion (area);
            g.addTransform (juce::AffineTransform::scale (static_cast<float> (density)));
            // A few more at each end, so the lines run on through the edges.
            drawMoments (g, first > 2 * reach ? first - 2 * reach : 0, std::min (to, last + 2 * reach), start);
        }
    }

    void drawMoments (juce::Graphics& g, std::uint64_t from, std::uint64_t to, std::uint64_t start)
    {
        constexpr auto top = static_cast<float> (above);
        const auto bottom = top + height;
        const auto levelY = [&] (const std::array<float, 2>& gains)
        {
            const auto gain = view == both ? std::max (gains[0], gains[1]) : gains[view == first ? 0u : 1u];
            // Below the scale the lines leave the graph.
            return juce::jlimit (top, bottom + 8.0f, top - juce::Decibels::gainToDecibels (gain, -100.0f) / 48.0f * height);
        };
        const auto reductionY = [&] (const std::array<float, 2>& db)
        {
            return juce::jlimit (top, bottom, top + (view == both ? std::max (db[0], db[1]) : db[view == first ? 0u : 1u]) / 20.0f * height);
        };
        juce::Path in, filled, out, side, gr;
        auto x = 0.0f;
        for (auto n = from; n < to; ++n)
        {
            const auto moment = history.read (n);
            x = static_cast<float> (static_cast<std::int64_t> (n) - static_cast<std::int64_t> (start)) + 0.5f;
            const juce::Point<float> i { x, levelY (moment.input) }, o { x, levelY (moment.output) }, r { x, reductionY (moment.reductionDb) }, s { x, levelY (moment.sidechain) };
            if (n == from)
            {
                filled.startNewSubPath (x, bottom);
                in.startNewSubPath (i);
                out.startNewSubPath (o);
                gr.startNewSubPath (r);
                side.startNewSubPath (s);
            }
            filled.lineTo (i.withY (std::min (i.y, bottom)));
            in.lineTo (i);
            out.lineTo (o);
            gr.lineTo (r);
            side.lineTo (s);
        }
        filled.lineTo (x, bottom);
        filled.closeSubPath();
        g.setGradientFill (juce::ColourGradient::vertical (colour (inputStyle["top"]).withAlpha (number (inputStyle["opacity"][0])), top,
            colour (inputStyle["bottom"]).withAlpha (number (inputStyle["opacity"][1])), bottom));
        g.fillPath (filled);
        g.setColour (colour (inputStyle["edge"]).withAlpha (number (inputStyle["edgeOpacity"])));
        g.strokePath (in, juce::PathStrokeType (number (inputStyle["width"])));
        output.draw (g, out);
        if (sidechainShown) sidechain.draw (g, side);
        reduction.draw (g, gr);
    }

    const PanelArt::Library& art;
    const LevelHistory& history;
    juce::var thresholdStyle;
    Trace thresholdLine;
    std::array<Threshold, 2> thresholds;
    juce::var inputStyle;
    Trace output, sidechain, reduction;
    bool sidechainShown = false;
    juce::Image strip, unrolled; // The second only for a scaled window.
    std::uint64_t drawn = 0; // How many moments the strip has.
    bool stale = true;
    int view = both;
    float height = 88.0f;
};

VisualizerPanel::VisualizerPanel (PanelArt::Library& library, PluginProcessor& processorToUse) : art (library), processor (processorToUse)
{
    setComponentID ("visualizerPanel");
    const auto* picture = art.part ("fold_visualizer");
    setSize (picture->bounds.getWidth(), picture->bounds.getHeight());
    graph = std::make_unique<Graph> (art, processor.getLevelHistory());
    addAndMakeVisible (*graph);
    for (int i = 0; i < 3; ++i)
    {
        auto* key = keys.add (new PanelButton (art, "visualizerChannel" + juce::String (i), picture->bounds.getPosition()));
        key->onClick = [this, i] { setView (i); };
        addAndMakeVisible (key);
    }
    setView (static_cast<int> (processor.getPanelSetting ("visualizerChannel", both)));
}

VisualizerPanel::~VisualizerPanel() = default;

void VisualizerPanel::setView (int newView)
{
    view = juce::jlimit (0, 2, newView);
    if (static_cast<int> (processor.getPanelSetting ("visualizerChannel", both)) != view)
        processor.setPanelSetting ("visualizerChannel", view);
    for (int i = 0; i < keys.size(); ++i) keys[i]->setLit (i == view);
    graph->setView (view);
}

void VisualizerPanel::update()
{
    if (const auto wanted = juce::jlimit (0, 2, static_cast<int> (processor.getPanelSetting ("visualizerChannel", both))); wanted != view)
        setView (wanted);

    // One line, or each channel's own where BOTH shows two that differ.
    const auto value = [this] (const juce::String& id) { auto& p = processor.getRangedParameter (id); return p.convertFrom0to1 (p.getValue()); };
    const auto midSide = CompressorParameters::isMidSide (juce::roundToInt (value (CompressorParameters::channelModeId)));
    const auto bypassed = value (BaParameters::bypass.id) >= 0.5f;
    std::array<Graph::Threshold, 2> lines;
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        const auto source = processor.getTotalNumInputChannels() < 2 ? 0u : ch; // Mono runs on channel 1's.
        lines[ch] = { processor.getThresholdAtInput (static_cast<int> (source)), view == both || view == (ch == 0 ? first : second),
            ! bypassed && value (CompressorParameters::compressionOff[source].first) < 0.5f, "THRESHOLD" };
    }
    if (view == both)
    {
        if (std::abs (lines[0].db - lines[1].db) < 0.05f && lines[0].active == lines[1].active) lines[1].shown = false;
        else
            for (std::size_t ch = 0; ch < 2; ++ch)
                lines[ch].label << (midSide ? (ch == 0 ? " M" : " S") : (ch == 0 ? " L" : " R"));
    }
    graph->update (std::move (lines));

    // With no filter the detector hears the input, so its trace would only cover that.
    // The filters as the sound has them: Ctrl Link puts channel 1's on both.
    const auto values = processor.readParameters();
    auto filtered = false;
    for (std::size_t ch = 0; ch < 2; ++ch)
        if (view == both || view == (ch == 0 ? first : second))
            filtered = filtered || values.controls (processor.getTotalNumInputChannels() < 2 ? 0 : static_cast<int> (ch)).scFilterMode != 0;
    graph->showSidechain (filtered);
    if (filtered != sidechainShown)
    {
        sidechainShown = filtered;
        repaint (legendArea());
    }
}

juce::Rectangle<int> VisualizerPanel::legendArea() const
{
    const auto& legend = art.layout()["fold_outs"]["style"]["sidechain"]["legend"];
    return juce::Rectangle<float> (number (legend["swatch"][0]), number (legend["textY"]) - 10.0f, 110.0f, 20.0f).getSmallestIntegerContainer();
}

std::vector<std::pair<juce::String, float>> VisualizerPanel::thresholdLines() const
{
    std::vector<std::pair<juce::String, float>> shown;
    for (const auto& t : graph->getThresholds())
        if (t.shown) shown.emplace_back (t.label, graph->thresholdY (t) + static_cast<float> (graph->getY()));
    return shown;
}

void VisualizerPanel::paint (juce::Graphics& g)
{
    art.drawPicture (g, "fold_visualizer", getPosition(), background);
    if (! sidechainShown) return;
    // Beside the printed names, only while its trace shows.
    const auto& style = art.layout()["fold_outs"]["style"]["sidechain"];
    const auto& legend = style["legend"];
    const auto swatch = [&legend] (int i) { return number (legend["swatch"][i]); };
    g.setColour (colour (style["color"]));
    g.fillRoundedRectangle (swatch (0), swatch (1), swatch (2), swatch (3), 1.0f);
    Op text;
    text.kind = Op::Kind::text;
    text.text = legend["text"].toString();
    text.size = number (legend["size"]);
    text.leftAligned = true;
    text.position = { number (legend["textX"]), number (legend["textY"]) };
    art.drawText (g, text, colour (legend["color"]));
}

//==============================================================================
// A band's key. Its lamp is a switch of its own.
class SidechainEqPanel::BandKey : public PanelButton
{
public:
    BandKey (PanelArt::Library& library, const juce::String& id, juce::Point<int> origin) : PanelButton (library, id, origin) {}
    std::function<void (bool onLamp)> onPress;

private:
    void mouseDown (const juce::MouseEvent& e) override
    {
        onLamp = e.position.x < 26.0f;
        PanelButton::mouseDown (e);
    }
    void clicked() override { onPress (std::exchange (onLamp, false)); }
    bool onLamp = false;
};

//==============================================================================
class SidechainEqPanel::Graph : public juce::Component
{
public:
    explicit Graph (SidechainEqPanel& owner) : panel (owner), curveStyle (owner.art.layout()["fold_outs"]["style"]["curve"])
    {
        const auto& folds = panel.art.layout()["fold_outs"];
        const auto& spec = folds["sidechainEq"]["graph"];
        // The dots at the edges need room around the scale.
        const auto scaleOnPanel = juce::Rectangle<float>::leftTopRightBottom (number (spec["hz20X"]), number (spec["plus12Y"]), number (spec["hz20000X"]), number (spec["minus12Y"]));
        setBounds (scaleOnPanel.toNearestInt().expanded (room));
        scale = scaleOnPanel - getPosition().toFloat();
        for (const auto& c : *folds["style"]["bandColors"].getArray()) colours.push_back (colour (c));
        fillOpacity = number (folds["style"]["fillOpacity"]);
        dots = folds["style"]["dots"];
    }

    float xFor (double hz) const { return scale.getX() + scale.getWidth() * static_cast<float> (std::log10 (hz / 20.0) / 3.0); }
    double hzFor (float x) const { return 20.0 * std::pow (1000.0, static_cast<double> ((x - scale.getX()) / scale.getWidth())); }
    float yFor (double db) const { return scale.getCentreY() - static_cast<float> (db / 24.0) * scale.getHeight(); }

    // Works the curves out again from the filters themselves, at the rate they run at.
    void rebuild()
    {
        const auto& shown = panel.state;
        stages.clear();
        if (shown.isUser())
            for (std::size_t band = 0; band < SidechainEq::bandCount; ++band)
                stages.push_back (SidechainEqFilter::design (band, shown.settings[band], shown.rate));
        else if (juce::isPositiveAndBelow (shown.position, static_cast<int> (SidechainFilterSettings::modes.size())))
            for (const auto& stage : SidechainFilterSettings::modes[static_cast<std::size_t> (shown.position)].stages)
                stages.push_back (SidechainFilter::design (stage, shown.rate));
        curve.clear();
        fills.assign (stages.size(), {});
        constexpr auto step = 2.0f;
        for (auto x = scale.getX(); x <= scale.getRight() + 0.5f; x += step)
        {
            const auto hz = std::min (hzFor (x), shown.rate * 0.499);
            auto total = 0.0;
            for (std::size_t i = 0; i < stages.size(); ++i)
            {
                const auto db = SidechainEqFilter::decibelsAt (stages[i], hz, shown.rate);
                total += db;
                if (shown.isUser() && SidechainEqFilter::hasEffect (i, shown.settings[i]))
                {
                    if (fills[i].isEmpty()) fills[i].startNewSubPath (scale.getX(), yFor (0.0));
                    fills[i].lineTo (x, limited (yFor (db)));
                }
            }
            const juce::Point<float> p { x, limited (yFor (total)) };
            if (x > scale.getX()) curve.lineTo (p);
            else curve.startNewSubPath (p);
        }
        for (auto& fill : fills)
            if (! fill.isEmpty())
            {
                fill.lineTo (scale.getRight(), yFor (0.0));
                fill.closeSubPath();
            }
        repaint();
    }

    juce::Point<float> dot (std::size_t band) const
    {
        const auto hz = static_cast<double> (panel.state.settings[band].frequencyHz);
        auto total = 0.0;
        for (const auto& stage : stages) total += SidechainEqFilter::decibelsAt (stage, std::min (hz, panel.state.rate * 0.499), panel.state.rate);
        return { xFor (hz), juce::jlimit (scale.getY(), scale.getBottom(), yFor (total)) };
    }

    void paint (juce::Graphics& g) override
    {
        {
            const juce::Graphics::ScopedSaveState saved (g);
            g.reduceClipRegion (scale.expanded (1.0f).toNearestInt());
            for (std::size_t i = 0; i < fills.size(); ++i)
            {
                g.setColour (colours[i % colours.size()].withAlpha (fillOpacity));
                g.fillPath (fills[i]);
            }
            curveStyle.draw (g, curve);
        }
        if (! panel.state.isUser()) return;
        // The selected dot last, on top.
        for (std::size_t i = 0; i < SidechainEq::bandCount; ++i)
            if (i != panel.selected && panel.state.settings[i].on) drawDot (g, i);
        drawDot (g, panel.selected);
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (dotAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto band = dotAt (e.position);
        if (band < 0 || ! e.mods.isLeftButtonDown()) return;
        panel.selectBand (static_cast<std::size_t> (band));
        dragged = band;
        moved = false;
        grab = dot (static_cast<std::size_t> (band)) - e.position;
        startY = e.position.y;
        startGainDb = panel.state.settings[static_cast<std::size_t> (band)].gainDb;
        forDragged ([] (juce::RangedAudioParameter& p) { p.beginChangeGesture(); });
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged < 0 || (! moved && e.getDistanceFromDragStart() < 2)) return;
        moved = true;
        const auto band = static_cast<std::size_t> (dragged);
        const auto set = [this, band] (Field field, float value)
        {
            auto& p = panel.parameter (band, field);
            p.setValueNotifyingHost (p.convertTo0to1 (value));
        };
        set (SidechainEq::frequency, static_cast<float> (juce::jlimit (20.0, 20000.0, hzFor (e.position.x + grab.x))));
        if (! SidechainEq::isCut (band))
        {
            // A shelf passes its corner at half its gain, so it takes twice as much to follow the mouse.
            const auto shelf = panel.state.settings[band].shape != SidechainEq::peak;
            const auto db = (startY - e.position.y) / scale.getHeight() * 24.0f * (shelf ? 2.0f : 1.0f);
            set (SidechainEq::gain, juce::jlimit (-SidechainEq::maximumGainDb, SidechainEq::maximumGainDb, startGainDb + db));
        }
        panel.switchBand (band, true);
        panel.update();
    }

    void mouseUp (const juce::MouseEvent&) override { release(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (const auto band = dotAt (e.position); band >= 0) panel.resetBand (static_cast<std::size_t> (band));
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (! panel.state.isUser() || dragged >= 0 || wheel.isInertial) return;
        const auto under = dotAt (e.position);
        const auto band = under >= 0 ? static_cast<std::size_t> (under) : panel.selected;
        const auto turn = (std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? -wheel.deltaX : wheel.deltaY) * (wheel.isReversed ? -1.0f : 1.0f);
        if (juce::exactlyEqual (turn, 0.0f)) return;
        panel.selectBand (band);
        auto& q = panel.parameter (band, SidechainEq::q);
        panel.setField (band, SidechainEq::q, q.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, q.getValue() + turn * 0.15f)));
        panel.switchBand (band, true);
        panel.update();
    }

    // Lets go of a dot: when the mouse does, or when the panel changes under it.
    void release()
    {
        if (dragged < 0) return;
        forDragged ([] (juce::RangedAudioParameter& p) { p.endChangeGesture(); });
        dragged = -1;
        held.clear();
    }

    ~Graph() override { release(); }

private:
    static constexpr int room = 10;

    float limited (float y) const { return juce::jlimit (scale.getY() - 20.0f, scale.getBottom() + 20.0f, y); }

    template <typename Action>
    void forDragged (Action&& action)
    {
        // The same ones are let go as were taken, even if another channel is on screen by then.
        if (held.empty())
        {
            held.push_back (&panel.parameter (static_cast<std::size_t> (dragged), SidechainEq::frequency));
            if (! SidechainEq::isCut (static_cast<std::size_t> (dragged)))
                held.push_back (&panel.parameter (static_cast<std::size_t> (dragged), SidechainEq::gain));
        }
        for (auto* p : held) action (*p);
    }

    int dotAt (juce::Point<float> position) const
    {
        if (! panel.state.isUser()) return -1;
        constexpr auto reach = 11.0f;
        auto nearest = -1;
        auto distance = reach;
        for (std::size_t i = 0; i < SidechainEq::bandCount; ++i)
            if (panel.state.settings[i].on || i == panel.selected)
                if (const auto d = dot (i).getDistanceFrom (position); d < distance)
                {
                    nearest = static_cast<int> (i);
                    distance = d;
                }
        return nearest;
    }

    void setHovered (int band)
    {
        if (band == hovered) return;
        hovered = band;
        repaint();
    }

    void drawDot (juce::Graphics& g, std::size_t band) const
    {
        const auto isSelected = band == panel.selected;
        const auto& look = dots[isSelected ? "selected" : static_cast<int> (band) == hovered ? "hover" : "normal"];
        const auto place = dot (band);
        const auto fill = colours[band];
        const auto circle = [&place] (float radius) { return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (place); };
        const auto on = panel.state.settings[band].on;
        if (isSelected)
        {
            g.setColour (fill.withAlpha (number (look["haloOpacity"]) * (on ? 1.0f : 0.4f)));
            g.fillEllipse (circle (number (look["haloRadius"])));
            g.setColour (colour (look["ring"]).withAlpha (on ? 1.0f : 0.5f));
            g.drawEllipse (circle (number (look["haloRadius"])), number (look["ringWidth"]));
        }
        const auto body = circle (number (look["radius"]));
        g.setColour (on ? fill : juce::Colour (0xff1b1916)); // A band that is off keeps only its ring.
        g.fillEllipse (body);
        g.setColour (colour (look["outline"]).withAlpha (on ? 1.0f : 0.6f));
        g.drawEllipse (body, number (look["width"]));
    }

    SidechainEqPanel& panel;
    Trace curveStyle;
    juce::Rectangle<float> scale;
    std::vector<juce::Colour> colours;
    float fillOpacity = 0.2f;
    juce::var dots;
    std::vector<SidechainFilter::Coefficients> stages;
    juce::Path curve;
    std::vector<juce::Path> fills;
    std::vector<juce::RangedAudioParameter*> held;
    int hovered = -1, dragged = -1;
    bool moved = false;
    juce::Point<float> grab;
    float startY = 0.0f, startGainDb = 0.0f;
};

//==============================================================================
SidechainEqPanel::SidechainEqPanel (PanelArt::Library& library, PluginProcessor& processorToUse, std::function<void()> onDropdown)
    : art (library), processor (processorToUse)
{
    setComponentID ("sidechainEqPanel");
    const auto* picture = art.part ("fold_sidechainEq");
    const auto origin = picture->bounds.getPosition();
    setSize (picture->bounds.getWidth(), picture->bounds.getHeight());

    const auto plain = [&] (const juce::String& id, std::function<void()> action)
    {
        addKey (std::make_unique<PanelButton> (art, id, origin)).onClick = std::move (action);
    };
    plain ("eqMode", std::move (onDropdown));
    for (int ch = 0; ch < 2; ++ch)
        plain ("eqChannel" + juce::String (ch + 1), [this, ch]
        {
            if (processor.isSidechainEqLinked()) return; // One EQ: there is no other to open.
            channel = ch;
            processor.setPanelSetting ("eqChannel", ch);
            update();
        });
    plain ("eqLink", [this]
    {
        const auto linking = ! processor.isSidechainEqLinked();
        processor.setSidechainEqLinked (linking, shownChannel());
        update();
    });
    for (std::size_t band = 0; band < SidechainEq::bandCount; ++band)
    {
        const auto name = juce::String (SidechainEq::bandNames[band]);
        auto key = std::make_unique<BandKey> (art, "eqBand" + (name == "HP" ? "Hp" : name == "LP" ? "Lp" : name), origin);
        // A click selects. The lamp, or the key of the band already selected, switches it.
        key->onPress = [this, band] (bool onLamp)
        {
            const auto toggles = onLamp || band == selected;
            selectBand (band);
            if (toggles) switchBand (band, ! state.settings[band].on);
            update();
        };
        addKey (std::move (key));
    }
    const std::array<const char*, 3> shapes { "eqShapeLow", "eqShapePeak", "eqShapeHigh" };
    for (std::size_t shape = 0; shape < shapes.size(); ++shape)
        plain (shapes[shape], [this, shape]
        {
            if (SidechainEq::isCut (selected)) return;
            setField (selected, SidechainEq::shape, static_cast<float> (shape));
            switchBand (selected, true);
            update();
        });
    for (std::size_t i = 0; i < knobs.size(); ++i)
    {
        dimCaptions.add (new PanelPatch (art, "dim_" + juce::String (knobIds[i]), origin));
        addChildComponent (dimCaptions.getLast());
        knobs[i] = std::make_unique<PanelKnob> (art, knobIds[i], knobIds[i], origin);
        knobs[i]->setHitRadius (24.0f);
        knobs[i]->setTitle (juce::String ("Sidechain EQ ") + SidechainEq::fieldNames[static_cast<std::size_t> (knobFields[i])]);
        // Turning a band's knob switches the band on.
        knobs[i]->onValueChange = [this] { switchBand (selected, true); };
        addAndMakeVisible (*knobs[i]);
    }
    graph = std::make_unique<Graph> (*this);
    addAndMakeVisible (*graph);
    update();
    attachKnobs();
}

SidechainEqPanel::~SidechainEqPanel()
{
    graph->release();
}

PanelButton& SidechainEqPanel::addKey (std::unique_ptr<PanelButton> key)
{
    addAndMakeVisible (*key);
    return *keys.add (key.release());
}

PanelButton* SidechainEqPanel::findKey (const juce::String& id) const
{
    for (auto* key : keys)
        if (key->getComponentID() == id) return key;
    return nullptr;
}

PanelKnob& SidechainEqPanel::knob (Field field) const
{
    return *knobs[field == SidechainEq::frequency ? 0u : field == SidechainEq::gain ? 1u : 2u];
}

juce::String SidechainEqPanel::readout (Field field) const
{
    return readouts[field == SidechainEq::frequency ? 0u : field == SidechainEq::gain ? 1u : 2u];
}

juce::Component& SidechainEqPanel::graphArea() const { return *graph; }
juce::Point<float> SidechainEqPanel::dotPosition (std::size_t band) const { return graph->dot (band); }

int SidechainEqPanel::shownChannel() const noexcept { return processor.isSidechainEqLinked() ? 0 : channel; }
int SidechainEqPanel::filterPosition() const noexcept
{
    // Linked, the one EQ is in use, and can be worked on, as soon as either channel is on USER.
    if (processor.isSidechainEqLinked() && processor.getSidechainFilter (1) == SidechainEq::userMode) return SidechainEq::userMode;
    return processor.getSidechainFilter (shownChannel());
}

void SidechainEqPanel::chooseFilter (int position)
{
    const auto shown = shownChannel();
    processor.setSidechainFilter (shown, position);
    if (processor.isSidechainEqLinked()) processor.setSidechainFilter (1 - shown, position);
    update();
}

void SidechainEqPanel::setMenuOpen (bool open) { findKey ("eqMode")->setLit (open); }

juce::RangedAudioParameter& SidechainEqPanel::parameter (std::size_t band, Field field) const
{
    const juce::String id (SidechainEq::parameterId (static_cast<std::size_t> (shownChannel()), band, field));
    return processor.getRangedParameter (id);
}

void SidechainEqPanel::setField (std::size_t band, Field field, float value)
{
    auto& p = parameter (band, field);
    const auto normalized = p.convertTo0to1 (value);
    if (juce::exactlyEqual (normalized, p.getValue())) return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (normalized);
    p.endChangeGesture();
}

void SidechainEqPanel::switchBand (std::size_t band, bool on) { setField (band, SidechainEq::on, on ? 1.0f : 0.0f); }

void SidechainEqPanel::resetBand (std::size_t band)
{
    for (std::size_t field = 0; field < SidechainEq::fieldIds.size(); ++field)
        if (const auto f = static_cast<Field> (field); SidechainEq::hasField (band, f))
            setField (band, f, parameter (band, f).convertFrom0to1 (parameter (band, f).getDefaultValue()));
    update();
}

void SidechainEqPanel::selectBand (std::size_t band)
{
    if (band == selected) return;
    processor.setPanelSetting ("eqBand", static_cast<int> (band));
    update();
}

bool SidechainEqPanel::isActive (Field field) const noexcept
{
    return state.isUser() && SidechainEq::hasField (selected, field);
}

void SidechainEqPanel::attachKnobs()
{
    for (std::size_t i = 0; i < knobs.size(); ++i)
    {
        dials[i].reset();
        const auto active = isActive (knobFields[i]);
        knobs[i]->setEnabled (active);
        knobs[i]->setPart (juce::String (knobIds[i]) + (active ? "" : "Off"));
        dimCaptions[static_cast<int> (i)]->setVisible (! active);
        if (active) dials[i] = DialAttachment::forScale (parameter (selected, knobFields[i]), *knobs[i], PanelArt::ControlSpec {});
    }
}

juce::Rectangle<int> SidechainEqPanel::readoutArea (std::size_t index) const
{
    const auto& spec = art.layout()["fold_outs"]["sidechainEq"]["readouts"][juce::Identifier (juce::String (knobIds[index]) + "Value")];
    return juce::Rectangle<float> (number (spec["size"][0]), number (spec["size"][1]))
        .withCentre ({ number (spec["centre"][0]), number (spec["centre"][1]) }).toNearestInt();
}

void SidechainEqPanel::update()
{
    // The session can bring its own band and channel while the window is open.
    channel = juce::jlimit (0, 1, static_cast<int> (processor.getPanelSetting ("eqChannel", 0)));
    const auto band = static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (SidechainEq::bandCount) - 1, static_cast<int> (processor.getPanelSetting ("eqBand", 1))));
    if (band != selected)
    {
        graph->release();
        selected = band;
        state.position = -1; // Show it all again.
    }
    State now;
    now.linked = processor.isSidechainEqLinked();
    now.channel = shownChannel();
    now.position = filterPosition();
    now.settings = processor.readSidechainEq (static_cast<std::size_t> (now.channel));
    now.rate = processor.getDetectorRate();
    if (now.position == state.position && now.channel == state.channel && now.linked == state.linked
        && juce::exactlyEqual (now.rate, state.rate) && now.settings == state.settings)
        return;
    // The knobs hold on to one band's settings of one channel.
    const auto reattach = now.channel != state.channel || now.position != state.position || now.linked != state.linked;
    if (reattach) graph->release();
    state = now;
    if (reattach && knobs[0] != nullptr) attachKnobs();

    findKey ("eqMode")->setChoice (state.position, SidechainEq::userMode + 1);
    findKey ("eqLink")->setLit (state.linked);
    for (int ch = 0; ch < 2; ++ch)
        findKey ("eqChannel" + juce::String (ch + 1))->setLit (state.linked || ch == state.channel);
    auto keyBand = 0u;
    for (auto* key : keys)
        if (auto* bandKey = dynamic_cast<BandKey*> (key))
        {
            bandKey->setInactive (! state.isUser());
            bandKey->setLit (keyBand == selected);
            bandKey->setLamp (state.settings[keyBand].on);
            ++keyBand;
        }
    const std::array<const char*, 3> shapes { "eqShapeLow", "eqShapePeak", "eqShapeHigh" };
    for (std::size_t shape = 0; shape < shapes.size(); ++shape)
    {
        auto* key = findKey (shapes[shape]);
        key->setInactive (! isActive (SidechainEq::shape));
        key->setLit (state.settings[selected].shape == static_cast<int> (shape));
    }
    for (std::size_t i = 0; i < readouts.size(); ++i)
    {
        juce::String text;
        if (isActive (knobFields[i]))
        {
            text = parameter (selected, knobFields[i]).getCurrentValueAsText();
            if (knobFields[i] == SidechainEq::gain) text = text.replaceCharacter ('-', 0x2212) + " dB";
        }
        if (text == readouts[i]) continue;
        readouts[i] = text;
        repaint (readoutArea (i));
    }
    graph->rebuild();
}

void SidechainEqPanel::paint (juce::Graphics& g)
{
    art.drawPicture (g, "fold_sidechainEq", getPosition(), background);
    Op text;
    text.kind = Op::Kind::text;
    text.size = number (art.layout()["fold_outs"]["style"]["readout"]["size"]);
    for (std::size_t i = 0; i < readouts.size(); ++i)
    {
        text.text = readouts[i];
        text.position = readoutArea (i).toFloat().getCentre();
        art.drawText (g, text, PanelArt::ivory);
    }
}
