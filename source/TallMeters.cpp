#include "TallMeters.h"

namespace
{
float number (const juce::var& v) { return static_cast<float> (static_cast<double> (v)); }
juce::Rectangle<int> area (const juce::var& v) { return { static_cast<int> (v[0]), static_cast<int> (v[1]), static_cast<int> (v[2]), static_cast<int> (v[3]) }; }

constexpr auto silent = -100.0f, quietest = -99.9f;
// Each reduction stays this long unless a deeper one comes, so that it can be read.
constexpr auto reductionHoldMs = 400.0;

juce::String withSign (float db)
{
    const auto rounded = static_cast<float> (juce::roundToInt (db * 10.0f)) * 0.1f;
    if (juce::approximatelyEqual (rounded, 0.0f)) return "0.0";
    return (rounded > 0.0f ? "+" : "") + juce::String (rounded, 1);
}
}

TallMeters::TallMeters (PanelArt::Library& library) : art (library)
{
    const auto& spec = art.layout()["tall_meters"];
    const auto bounds = area (spec["bounds"]);
    origin = bounds.getPosition();
    setBounds (bounds);
    extra = static_cast<int> (spec["extra"]);

    const auto& bars = spec["segments"];
    barsLeft = number (bars["x_start"]);
    pitch = number (bars["pitch"]);
    segments = static_cast<int> (bars["count"]);
    levelRange = -number (spec["level_from_db"]);
    reductionRange = number (spec["reduction_to_db"]);
    for (int r = 0; r < rowCount; ++r)
        rows[static_cast<std::size_t> (r)].centreY = number (r < levelRows ? spec["level_rows"][r] : spec["reduction_rows"][r - levelRows]);

    const auto& numbers = spec["readouts"];
    numbersRight = number (numbers["right"]);
    numberSize = number (numbers["size"]);
    numberArea = { static_cast<int> (numbers["width"]), static_cast<int> (numbers["height"]) };
    midSideArea = area (spec["mid_side_bounds"]) - origin;

    highest.fill (silent);
    writePeaks();
    for (int ch = 0; ch < 2; ++ch) show (levelRows + ch, 0, "0.0", false);
    setTitle ("Meters");
}

juce::Rectangle<int> TallMeters::readoutArea (int row) const
{
    const auto centre = juce::roundToInt (rows[static_cast<std::size_t> (row)].centreY);
    return juce::Rectangle<int> (numberArea.x, numberArea.y).withPosition (juce::roundToInt (numbersRight) - numberArea.x + 4, centre - numberArea.y / 2) - origin;
}

juce::Rectangle<int> TallMeters::barArea (int row, int first, int last) const
{
    constexpr auto halfRow = 7.0f; // The rows are 14 apart.
    const auto y = rows[static_cast<std::size_t> (row)].centreY - halfRow;
    return juce::Rectangle<float>::leftTopRightBottom (barsLeft + pitch * static_cast<float> (first), y, barsLeft + pitch * static_cast<float> (last), y + 2.0f * halfRow).toNearestInt() - origin;
}

void TallMeters::show (int row, int lit, const juce::String& text, bool over)
{
    auto& r = rows[static_cast<std::size_t> (row)];
    if (r.lit != lit)
    {
        r.lit = lit;
        repaint (barArea (row, 0, segments));
    }
    if (r.text != text || r.over != over)
    {
        r.text = text;
        r.over = over;
        repaint (readoutArea (row));
    }
}

void TallMeters::writePeaks()
{
    for (int r = 0; r < levelRows; ++r)
    {
        const auto db = highest[static_cast<std::size_t> (r)];
        const auto text = db < quietest ? juce::String (juce::CharPointer_UTF8 ("-\xe2\x88\x9e")) : withSign (db);
        show (r, rows[static_cast<std::size_t> (r)].lit, text, db > 0.0f);
    }
}

void TallMeters::resetPeaks()
{
    highest.fill (silent);
    writePeaks();
}

void TallMeters::update (const std::array<float, 4>& barsDb, const std::array<float, 4>& peaksDb, std::array<float, 2> reductionDb, bool midSide, double nowMs)
{
    for (std::size_t r = 0; r < static_cast<std::size_t> (levelRows); ++r)
    {
        highest[r] = std::max (highest[r], peaksDb[r]);
        // A segment lights once the level reaches its middle, as on the plain strip.
        const auto reached = (barsDb[r] / levelRange + 1.0f) * static_cast<float> (segments);
        show (static_cast<int> (r), juce::jlimit (0, segments, static_cast<int> (std::floor (reached + 0.5f))), rows[r].text, rows[r].over);
    }
    writePeaks();
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        const auto reduction = std::max (0.0f, reductionDb[ch]);
        if (reduction >= shownReduction[ch] || nowMs >= reductionUntilMs[ch])
        {
            shownReduction[ch] = reduction;
            reductionUntilMs[ch] = nowMs + reductionHoldMs;
        }
        const auto reached = reduction / reductionRange * static_cast<float> (segments);
        show (levelRows + static_cast<int> (ch), juce::jlimit (0, segments, static_cast<int> (std::floor (reached + 0.5f))), withSign (-shownReduction[ch]), false);
    }
    if (midSide != midSideNames)
    {
        midSideNames = midSide;
        repaint (midSideArea);
    }
}

bool TallMeters::hitTest (int x, int y)
{
    return readoutArea (0).getUnion (readoutArea (levelRows - 1)).contains (x, y);
}

void TallMeters::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() && hitTest (e.x, e.y)) resetPeaks();
}

void TallMeters::paint (juce::Graphics& g)
{
    art.drawPicture (g, "tallMeters", origin, picture);
    if (midSideNames) art.draw (g, "lit_tallMidSide", 0, origin);
    for (int r = 0; r < rowCount; ++r)
    {
        const auto& row = rows[static_cast<std::size_t> (r)];
        if (row.lit > 0)
        {
            // Levels grow from the left, reduction from 0 dB at the right.
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (r < levelRows ? barArea (r, 0, row.lit) : barArea (r, segments - row.lit, segments));
            art.draw (g, "tallBars", 0, origin);
        }
        PanelArt::Op op;
        op.kind = PanelArt::Op::Kind::text;
        op.text = row.text;
        op.size = numberSize;
        op.rightAligned = true;
        op.position = juce::Point<float> (numbersRight, row.centreY) - origin.toFloat();
        art.drawText (g, op, row.over ? PanelArt::red : PanelArt::ivory);
    }
}
