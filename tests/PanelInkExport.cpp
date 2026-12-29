#include <PanelArt.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

// Not a check but a step of the panel art's build (tools/panel-art/README.md): writes the
// printed legends as stencils, which Blender then prints on the metal. Hidden; run with
//   LUMIERE_PANEL_INK=<folder> Tests "[.panel-ink]"
namespace
{
using PanelArt::Op;
constexpr int inkScale = 4;

juce::Colour inkFor (const Op& op, bool on)
{
    const auto& c = op.control;
    const auto highlights = c.startsWith ("meterGr") || c.startsWith ("meterIn") || c.startsWith ("meterOut") || c == "lfm" || c == "headroom"
        || c == "inGain" || c == "outGain" || c == "mix" || c == "monitor" || c == "oversampling";
    return highlights ? (on && op.kind == Op::Kind::text ? PanelArt::amber : PanelArt::ivory) : op.colour;
}

void drawIcons (juce::Graphics& g, bool on)
{
    g.setColour (on ? juce::Colour (255, 176, 69) : juce::Colour (173, 158, 134));
    juce::Path power;
    power.addCentredArc (1253, 24, 7.5f, 7.5f, 0, juce::degreesToRadians (35.0f), juce::degreesToRadians (325.0f), true);
    g.strokePath (power, juce::PathStrokeType (2.0f));
    g.fillRect (1252.0f, 14.0f, 2.0f, 9.0f);
    for (const auto centre : { juce::Point<float> (924, 24), juce::Point<float> (23, 252) })
    {
        for (const auto offset : { juce::Point<float> (-8, -4), juce::Point<float> (-1, -3) })
            g.drawRoundedRectangle (juce::Rectangle<float> (9, 7).withPosition (centre + offset).reduced (0.5f), 2.5f, 1.0f);
        g.fillRect (centre.x - 3, centre.y - 0.5f, 6.0f, 1.0f);
    }
    // The meter strip's key: + opens it, - closes it.
    g.fillRect (juce::Rectangle<float> (9.0f, 1.6f).withCentre ({ 63, 644 }));
    if (! on) g.fillRect (juce::Rectangle<float> (1.6f, 9.0f).withCentre ({ 63, 644 }));
}

void drawBrand (juce::Graphics& g, PanelArt::Library& art)
{
    const auto left = [&] (const char* text, float x, float y, float size)
    {
        Op op;
        op.kind = Op::Kind::text;
        op.text = text;
        op.size = size;
        op.position = { x + juce::GlyphArrangement::getStringWidth (art.font (size), op.text) * 0.5f, y };
        art.drawText (g, op, PanelArt::ivory);
    };
    left ("L U M I E R E", 100, 17, 22);
    left ("B E Y O N D  A N A L O G", 101, 34, 10);
    Op badge;
    badge.kind = Op::Kind::text;
    badge.text = "BA";
    badge.size = 23;
    badge.position = { 65, 24 };
    art.drawText (g, badge, juce::Colour (11, 10, 8));
    g.setColour (juce::Colour (117, 108, 86));
    for (const auto x : { 453.0f, 815.0f }) g.fillRect (x - 0.375f, 11.0f, 0.75f, 25.0f);
}
}

static void save (const juce::Image& image, const juce::File& file)
{
    REQUIRE (file.deleteFile());
    juce::FileOutputStream out (file);
    REQUIRE (out.openedOk());
    REQUIRE (juce::PNGImageFormat().writeImageToStream (image, out));
}

TEST_CASE ("Panel legends as print stencils", "[.panel-ink]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto* path = std::getenv ("LUMIERE_PANEL_INK");
    REQUIRE (path != nullptr);
    const auto folder = juce::File (juce::String::fromUTF8 (path));
    REQUIRE (folder.createDirectory().wasOk());
    juce::SharedResourcePointer<PanelArt::Library> art;
    for (const auto* rate : { "AUTO", "x1", "x2", "x4", "x8", "x16" })
        for (const bool on : { false, true })
        {
            juce::Image image (juce::Image::ARGB, art->canvas().x * inkScale, art->canvas().y * inkScale, true, juce::SoftwareImageType());
            {
                juce::Graphics g (image);
                g.addTransform (juce::AffineTransform::scale (static_cast<float> (inkScale)));
                drawBrand (g, *art);
                drawIcons (g, on);
                for (auto op : art->scene())
                {
                    if (op.kind == Op::Kind::image || op.kind == Op::Kind::vu || op.kind == Op::Kind::lamp) continue;
                    op.colour = inkFor (op, on);
                    if (op.control.startsWith ("channelName"))
                        op.text = op.control.endsWith ("1") ? (on ? "M" : "L") : (on ? "S" : "R");
                    if (op.control == "oversampling" && op.kind == Op::Kind::text) op.text = rate;
                    art->drawShape (g, op);
                }
            }
            save (image, folder.getChildFile (juce::String ("ink-") + rate + (on ? "-on.png" : "-off.png")));
        }

    // The taller meter strip's, moved up by as much as it is taller: it reaches below the canvas.
    const auto& tall = art->layout()["tall_meters"];
    for (const bool midSide : { false, true })
    {
        juce::Image image (juce::Image::ARGB, art->canvas().x * inkScale, art->canvas().y * inkScale, true, juce::SoftwareImageType());
        {
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::translation (0.0f, -static_cast<float> (tall["extra"])).scaled (static_cast<float> (inkScale)));
            for (const auto& words : *tall["texts"].getArray())
            {
                auto op = PanelArt::opFrom (words);
                if (midSide) op.text = tall["mid_side"].getProperty (juce::Identifier (op.text), op.text).toString();
                art->drawShape (g, op);
            }
        }
        save (image, folder.getChildFile (midSide ? "ink-tall-ms.png" : "ink-tall-lr.png"));
    }
}
