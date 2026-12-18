#include "PanelArt.h"
#include <BinaryData.h>

namespace PanelArt
{
namespace
{
    // Embedded files by their original names (BinaryData mangles them).
    juce::MemoryBlock embedded (const juce::String& fileName)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (fileName == BinaryData::originalFilenames[i])
            {
                int size = 0;
                if (const auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    return { data, static_cast<std::size_t> (size) };
            }
        jassertfalse; // The layout names a file that isn't embedded.
        return {};
    }

    juce::var parse (const juce::String& fileName)
    {
        const auto block = embedded (fileName);
        return juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (block.getData()), static_cast<int> (block.getSize())));
    }

    float number (const juce::var& v, float fallback = 0.0f) { return v.isVoid() ? fallback : static_cast<float> (static_cast<double> (v)); }
    juce::Point<float> point (const juce::var& v)
    {
        if (! v.isArray() || v.size() < 2) return {};
        return { number (v[0]), number (v[1]) };
    }
    juce::Colour colour (const juce::var& v)
    {
        return juce::Colour (static_cast<juce::uint8> (static_cast<int> (v[0])), static_cast<juce::uint8> (static_cast<int> (v[1])),
            static_cast<juce::uint8> (static_cast<int> (v[2])));
    }
}

int densityFor (juce::Graphics& g) noexcept
{
    return g.getInternalContext().getPhysicalPixelScaleFactor() > 1.01f ? 2 : 1;
}

int Library::frameForDegrees (float degrees) noexcept
{
    return juce::jlimit (0, 128, juce::roundToInt ((degrees + 135.0f) * 128.0f / 270.0f));
}

Library::Library()
{
    const auto manifest = parse ("runtime-manifest.json");
    layoutJson = parse ("panel-layout.json");
    canvasSize = point (layoutJson["canvas_logical"]).toInt();

    const auto addResources = [this, &manifest] (const juce::var& table, bool external)
    {
        if (const auto* entries = table.getDynamicObject())
            for (const auto& entry : entries->getProperties())
            {
                const auto& r = entry.value;
                Resource resource;
                resource.id = entry.name.toString();
                resource.frameCount = static_cast<int> (r["frame_count"]);
                resource.columns = static_cast<int> (r["grid"][0]);
                for (int density = 1; density <= 2; ++density)
                {
                    const juce::Identifier key (juce::String { density });
                    const auto file = r["densities"][key].toString();
                    resource.files[static_cast<std::size_t> (density - 1)] = file;
                    const auto cell = external ? r["cell_px"][key] : manifest["files"][juce::Identifier (file)]["cell_px"];
                    resource.cellPixels[static_cast<std::size_t> (density - 1)] = point (cell).toInt();
                }
                resource.logicalCell = resource.cellPixels[0].toFloat();
                resource.centreOffset = point (r["centre_offset_logical"]);
                const auto& hit = r["suggested_hit_area"];
                if (hit["shape"].toString() == "circle")
                    resource.hitRadius = number (hit["radius_logical"]);
                else if (hit["shape"].toString() == "rectangle")
                    resource.hitRect = { number (hit["bounds_logical"][0]), number (hit["bounds_logical"][1]),
                        number (hit["bounds_logical"][2]), number (hit["bounds_logical"][3]) };
                resources.push_back (resource);
            }
    };
    addResources (manifest["resources"], false);
    addResources (manifest["external_resources"], true);

    if (const auto* list = layoutJson["controls"].getArray())
        for (const auto& c : *list)
        {
            ControlSpec spec { c["id"].toString(), c["art"].toString(), c["label"].toString(), point (c["centre"]), {},
                c["hit_area"]["shape"].toString() == "circle" ? number (c["hit_area"]["radius"]) : 0.0f };
            if (const auto* positions = c["scale"]["positions"].getArray())
                for (const auto& p : *positions)
                    spec.scale.push_back ({ p["value"], number (p["angle_degrees"]), p.hasProperty ("frame") ? static_cast<int> (p["frame"]) : -1 });
            controls.push_back (std::move (spec));
        }

    if (const auto* list = layoutJson["scenes"]["default"].getArray())
        for (const auto& o : *list)
        {
            Op op;
            const auto kind = o["op"].toString();
            op.kind = kind == "text" ? Op::Kind::text : kind == "circle" ? Op::Kind::circle : kind == "polyline" ? Op::Kind::polyline
                    : kind == "lamp"   ? Op::Kind::lamp : kind == "vu" ? Op::Kind::vu : Op::Kind::image;
            op.control = o["control"].toString();
            op.resource = o["resource"].toString();
            op.text = o["text"].toString();
            op.frame = static_cast<int> (o["frame"]);
            op.position = point (o.hasProperty ("anchor") ? o["anchor"] : o["centre"]);
            op.size = number (o["size"]);
            op.radius = number (o["radius"]);
            op.width = number (o["width"], 1.0f);
            op.rotation = number (o["rotation"]);
            op.rightAligned = o["alignment"].toString() == "rm";
            if (o.hasProperty ("color")) op.colour = colour (o["color"]);
            if (o.hasProperty ("tint_rgb")) op.colour = colour (o["tint_rgb"]);
            if (const auto* points = o["points"].getArray())
                for (const auto& p : *points)
                    op.points.push_back (point (p));
            ops.push_back (std::move (op));
        }

    const auto fontData = embedded ("BarlowCondensed-Medium.ttf");
    typeface = juce::Typeface::createSystemTypefaceFor (fontData.getData(), fontData.getSize());
}

const Resource* Library::resource (const juce::String& id) const
{
    for (const auto& r : resources)
        if (r.id == id) return &r;
    jassertfalse; // The layout names a resource the manifest doesn't have.
    return nullptr;
}

const ControlSpec* Library::control (const juce::String& id) const
{
    for (const auto& c : controls)
        if (c.id == id) return &c;
    return nullptr;
}

const juce::Image& Library::image (const Resource& r, int density)
{
    const auto index = static_cast<std::size_t> (density > 1 ? 1 : 0);
    auto& image = images[r.id][index];
    if (image.isNull())
    {
        const auto block = embedded (r.files[index]);
        image = juce::ImageFileFormat::loadFrom (block.getData(), block.getSize());
    }
    return image;
}

void Library::draw (juce::Graphics& g, const juce::String& resourceId, int frame, juce::Point<float> centre, float opacity)
{
    const auto* r = resource (resourceId);
    if (r == nullptr || opacity <= 0.0f) return;
    const auto density = densityFor (g);
    const auto index = static_cast<std::size_t> (density - 1);
    const auto& atlas = image (*r, density);
    const auto cell = r->cellPixels[index];
    frame = juce::jlimit (0, r->frameCount - 1, frame);
    const juce::Rectangle<int> source { (frame % r->columns) * cell.x, (frame / r->columns) * cell.y, cell.x, cell.y };
    const auto topLeft = centre + r->centreOffset - r->logicalCell * 0.5f;
    const juce::Graphics::ScopedSaveState state (g);
    g.setOpacity (opacity);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (atlas.getClippedImage (source),
        juce::AffineTransform::scale (1.0f / static_cast<float> (density)).translated (topLeft));
}

juce::Font Library::font (float size) const
{
    return juce::Font (juce::FontOptions (typeface).withPointHeight (size));
}

void Library::drawText (juce::Graphics& g, const Op& op, juce::Colour c) const
{
    const juce::Graphics::ScopedSaveState state (g);
    const auto f = font (op.size);
    g.setFont (f);
    g.setColour (c);
    if (! juce::exactlyEqual (op.rotation, 0.0f)) // Positive is counter-clockwise, as exported.
        g.addTransform (juce::AffineTransform::rotation (-juce::degreesToRadians (op.rotation), op.position.x, op.position.y));
    const auto lines = juce::StringArray::fromLines (op.text);
    // Lines sit an ascent apart, and the block is centred on the anchor.
    const auto pitch = lines.size() > 1 ? f.getAscent() : f.getHeight();
    auto top = op.position.y - (pitch * static_cast<float> (lines.size() - 1) + f.getHeight()) * 0.5f;
    for (const auto& line : lines)
    {
        constexpr auto width = 400.0f;
        const juce::Rectangle<float> box { op.rightAligned ? op.position.x - width : op.position.x - width * 0.5f, top, width, f.getHeight() };
        g.drawText (line, box, op.rightAligned ? juce::Justification::centredRight : juce::Justification::centred, false);
        top += pitch;
    }
}

void Library::drawShape (juce::Graphics& g, const Op& op) const
{
    switch (op.kind)
    {
        case Op::Kind::text:
            drawText (g, op);
            break;
        case Op::Kind::circle:
        case Op::Kind::lamp:
            g.setColour (op.colour);
            g.fillEllipse (juce::Rectangle<float> (op.radius * 2.0f, op.radius * 2.0f).withCentre (op.position));
            break;
        case Op::Kind::polyline:
        {
            juce::Path path;
            for (std::size_t i = 0; i < op.points.size(); ++i)
                i == 0 ? path.startNewSubPath (op.points[i]) : path.lineTo (op.points[i]);
            g.setColour (op.colour);
            g.strokePath (path, juce::PathStrokeType (op.width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
        case Op::Kind::image:
        case Op::Kind::vu:
            break;
    }
}
}
