#include "PanelArt.h"
#include <BinaryData.h>

namespace PanelArt
{
namespace
{
    // An embedded file by its original name (BinaryData mangles them).
    std::pair<const char*, int> embedded (const juce::String& fileName)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (fileName == BinaryData::originalFilenames[i])
            {
                int size = 0;
                if (const auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    return { data, size };
            }
        jassertfalse; // The parts list names a file that isn't embedded.
        return { nullptr, 0 };
    }

    juce::var parse (const juce::String& fileName)
    {
        const auto [data, size] = embedded (fileName);
        return juce::JSON::parse (juce::String::fromUTF8 (data, size));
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

    // A .frames file: "LPF1", a count, then (number, offset, size) per frame.
    std::vector<Part::Frame> frameTable (const char* data, int size)
    {
        std::vector<Part::Frame> frames;
        if (size < 8 || std::memcmp (data, "LPF1", 4) != 0) return frames;
        const auto count = static_cast<int> (juce::ByteOrder::littleEndianInt (data + 4));
        if (count < 0 || count > (size - 8) / 12) return frames;
        for (int i = 0; i < count; ++i)
        {
            const auto value = [&] (int field) { return static_cast<int> (juce::ByteOrder::littleEndianInt (data + 8 + 12 * i + 4 * field)); };
            const Part::Frame frame { value (0), value (1), value (2) };
            if (frame.offset < 0 || frame.size <= 0 || frame.offset > size - frame.size) return {};
            frames.push_back (frame);
        }
        return frames;
    }

    // How much of the part shows at a pixel centre, in logical pixels from its top left.
    float coverage (const Part& part, float x, float y)
    {
        const auto w = static_cast<float> (part.bounds.getWidth()), h = static_cast<float> (part.bounds.getHeight());
        if (part.circle > 0.0f)
            return juce::jlimit (0.0f, 1.0f, (part.circle - std::hypot (x - w * 0.5f, y - h * 0.5f)) / part.feather);
        auto shown = 1.0f;
        if (part.feather > 0.0f)
            shown = juce::jlimit (0.0f, 1.0f, std::min ({ x, y, w - x, h - y }) / part.feather);
        if (part.corner > 0.0f)
        {
            const auto dx = std::max (0.0f, part.corner - std::min (x, w - x)), dy = std::max (0.0f, part.corner - std::min (y, h - y));
            shown *= juce::jlimit (0.0f, 1.0f, (part.corner - std::hypot (dx, dy)) * static_cast<float> (part.density) + 0.5f);
        }
        return shown;
    }

    // The frame with the part's soft edge, averaged down when fewer pixels are wanted.
    juce::Image finish (const juce::Image& decoded, const Part& part, int density)
    {
        const auto step = part.density / density;
        const auto w = decoded.getWidth() / step, h = decoded.getHeight() / step;
        const auto source = decoded.convertedToFormat (juce::Image::ARGB);
        juce::Image result (juce::Image::ARGB, w, h, false);
        const juce::Image::BitmapData in (source, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData out (result, juce::Image::BitmapData::writeOnly);
        const auto area = step * step;
        const auto masked = part.circle > 0.0f || part.feather > 0.0f || part.corner > 0.0f;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                int a = area / 2, r = a, g = a, b = a;
                for (int j = 0; j < step; ++j)
                {
                    const auto* p = reinterpret_cast<const juce::PixelARGB*> (in.getPixelPointer (x * step, y * step + j));
                    for (int i = 0; i < step; ++i, ++p)
                    {
                        a += p->getAlpha();
                        r += p->getRed();
                        g += p->getGreen();
                        b += p->getBlue();
                    }
                }
                juce::PixelARGB pixel (static_cast<juce::uint8> (a / area), static_cast<juce::uint8> (r / area),
                    static_cast<juce::uint8> (g / area), static_cast<juce::uint8> (b / area));
                if (masked)
                    pixel.multiplyAlpha (coverage (part, (static_cast<float> (x) + 0.5f) / static_cast<float> (density), (static_cast<float> (y) + 0.5f) / static_cast<float> (density)));
                *reinterpret_cast<juce::PixelARGB*> (out.getPixelPointer (x, y)) = pixel;
            }
        return result;
    }
}

int densityFor (juce::Graphics& g) noexcept
{
    return g.getInternalContext().getPhysicalPixelScaleFactor() > 1.01f ? 2 : 1;
}

bool isPixelForPixel (juce::Graphics& g) noexcept
{
    return std::abs (g.getInternalContext().getPhysicalPixelScaleFactor() - static_cast<float> (densityFor (g))) < 0.0005f;
}

int Library::frameForDegrees (float degrees) noexcept
{
    return juce::jlimit (0, 128, juce::roundToInt ((degrees + 135.0f) * 128.0f / 270.0f));
}

Library::Library()
{
    layoutJson = parse ("panel-layout.json");
    canvasSize = point (layoutJson["canvas_logical"]).toInt();

    const auto manifest = parse ("panel-parts.json");
    if (const auto* entries = manifest["parts"].getDynamicObject())
        for (const auto& entry : entries->getProperties())
        {
            const auto& p = entry.value;
            Part part;
            part.id = entry.name.toString();
            const auto& rect = p["rect"];
            part.bounds = { static_cast<int> (rect[0]), static_cast<int> (rect[1]), static_cast<int> (rect[2]), static_cast<int> (rect[3]) };
            part.density = static_cast<int> (p.getProperty ("pixels_per_unit", manifest["pixels_per_unit"]));
            part.circle = number (p["circle"]);
            part.feather = number (p["feather"]);
            part.corner = number (p["corner"]);
            const auto [data, size] = embedded (p["file"].toString());
            part.data = data;
            part.fixed = part.density <= 2 && ! part.id.startsWith ("plate_");
            part.frames = frameTable (data, size);
            jassert (! part.frames.empty());
            if (const auto* pivots = p["pivots"].getArray())
                for (const auto& pivot : *pivots) needlePivots.push_back (point (pivot));
            parts.push_back (std::move (part));
        }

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

    const auto [font, fontSize] = embedded ("BarlowCondensed-Medium.ttf");
    typeface = juce::Typeface::createSystemTypefaceFor (font, static_cast<std::size_t> (fontSize));
}

const Part* Library::part (const juce::String& id) const
{
    for (const auto& p : parts)
        if (p.id == id) return &p;
    jassertfalse; // The panel names a part the art doesn't have.
    return nullptr;
}

const ControlSpec* Library::control (const juce::String& id) const
{
    for (const auto& c : controls)
        if (c.id == id) return &c;
    return nullptr;
}

namespace
{
// Fills whole pixels: `offset` is where the picture starts within its first one.
juce::Image scaledTo (const juce::Image& source, const Part& p, float scale, juce::Point<float> offset, int density)
{
    const auto pixels = [scale] (int logical, float start) { return static_cast<int> (std::ceil (static_cast<float> (logical) * scale + start - 0.01f)); };
    juce::Image made (juce::Image::ARGB, pixels (p.bounds.getWidth(), offset.x), pixels (p.bounds.getHeight(), offset.y), true);
    juce::Graphics g (made);
    // On the Mac "high" is no sharper here, and shifts things by up to a quarter pixel.
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImageTransformed (source, juce::AffineTransform::scale (scale / static_cast<float> (density)).translated (offset));
    return made;
}

juce::Point<float> wholePixels (juce::Point<float> p) { return { std::floor (p.x + 0.001f), std::floor (p.y + 0.001f) }; }
}

const Part::Frame& Library::nearest (const Part& p, int number) const
{
    return *std::min_element (p.frames.begin(), p.frames.end(), [number] (const auto& a, const auto& b)
        { return std::abs (a.number - number) < std::abs (b.number - number); });
}

juce::Image Library::decode (const Part& p, const Part::Frame& frame, int density)
{
    ++decoded;
    const auto picture = juce::ImageFileFormat::loadFrom (p.data + frame.offset, static_cast<std::size_t> (frame.size));
    return picture.isNull() ? juce::Image() : finish (picture, p, density);
}

const juce::Image* Library::recall (const Part& p, int frame, int density, float scale, juce::Point<float> offset)
{
    const auto found = std::find_if (cache.begin(), cache.end(), [&] (const Cached& c)
        { return c.part == &p && c.frame == frame && c.density == density && std::abs (c.scale - scale) < 1.0e-5f && c.offset.getDistanceFrom (offset) < 0.01f; });
    if (found == cache.end()) return nullptr;
    cache.splice (cache.begin(), cache, found);
    return &cache.front().image;
}

juce::Image Library::remember (const Part& p, int frame, int density, juce::Image image, float scale, juce::Point<float> offset)
{
   #if JUCE_MAC || JUCE_IOS
    constexpr std::size_t copies = 2; // CoreGraphics keeps its own once an image is drawn.
   #else
    constexpr std::size_t copies = 1;
   #endif
    const auto bytes = static_cast<std::size_t> (image.getWidth()) * static_cast<std::size_t> (image.getHeight()) * 4 * copies;
    cache.push_front ({ &p, frame, density, scale, offset, image, bytes });
    // The panels' own pictures are needed by every paint: they stay, and don't take room
    // from the moving ones.
    const auto stays = [] (const Part& kept) { return kept.id == "base" || kept.id == "inside" || kept.id.startsWith ("fold_"); };
    if (stays (p)) return image;
    cacheBytes += bytes;
    for (auto old = std::prev (cache.end()); cacheBytes > cacheLimitBytes && old != cache.begin();)
    {
        const auto next = std::prev (old);
        if (! stays (*old->part))
        {
            cacheBytes -= old->bytes;
            cache.erase (old);
        }
        old = next;
    }
    return image;
}

juce::Image Library::image (const Part& p, int number, int density)
{
    if (p.frames.empty()) return {};
    density = p.density % density == 0 ? density : p.density;
    const auto& frame = nearest (p, number);
    if (const auto* known = recall (p, frame.number, density)) return *known;
    const auto made = decode (p, frame, density);
    return made.isNull() ? made : remember (p, frame.number, density, made);
}

juce::Image Library::scaledImage (const Part& p, int number, float scale, juce::Point<float> offset)
{
    if (p.frames.empty()) return {};
    const auto density = p.density; // Small words stay sharper from the finest art.
    const auto& frame = nearest (p, number);
    if (const auto* known = recall (p, frame.number, density, scale, offset)) return *known;
    const auto made = image (p, frame.number, density); // Kept, for the next size while the window is dragged.
    if (made.isNull()) return {};
    return remember (p, frame.number, density, scaledTo (made, p, scale, offset, density), scale, offset);
}

void Library::draw (juce::Graphics& g, const juce::String& partId, int frame, juce::Point<int> origin, float opacity, juce::Point<int> moved)
{
    const auto* p = part (partId);
    if (p == nullptr || opacity <= 0.0f) return;
    const juce::Graphics::ScopedSaveState state (g);
    g.setOpacity (opacity);
    if (p->fixed && ! isPixelForPixel (g))
    {
        const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); // Pixel for pixel.
        const auto place = (p->bounds.getPosition() + moved).toFloat() * scale, start = wholePixels (place);
        g.drawImageTransformed (scaledImage (*p, frame, scale, place - start),
            juce::AffineTransform::translation (start).scaled (1.0f / scale).translated (-(origin + moved).toFloat()));
        return;
    }
    const auto density = p->density > 2 ? p->density : densityFor (g);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (image (*p, frame, density), juce::AffineTransform::scale (1.0f / static_cast<float> (density)).translated ((p->bounds.getPosition() - origin).toFloat()));
}

int Library::picturesHeld() const
{
    return static_cast<int> (std::count_if (pictures.begin(), pictures.end(), [] (const auto& one) { return ! one.expired(); }));
}

void Library::drawPicture (juce::Graphics& g, const juce::String& partId, juce::Point<int> place, std::shared_ptr<const Picture>& held)
{
    const auto* p = part (partId);
    if (p == nullptr) return;
    if (isPixelForPixel (g))
    {
        held = nullptr;
        return draw (g, partId, 0, p->bounds.getPosition());
    }

    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto top = juce::Point<float> (0.0f, static_cast<float> (place.y) * scale);
    const auto offset = (top - wholePixels (top)).y;
    const auto fits = [&] (const std::shared_ptr<const Picture>& one)
        { return one != nullptr && one->part == p && std::abs (one->scale - scale) < 1.0e-5f && std::abs (one->offset - offset) < 0.01f; };
    if (! fits (held))
    {
        held = nullptr;
        for (const auto& one : pictures)
            if (const auto shown = one.lock(); fits (shown)) held = shown;
        if (held == nullptr)
        {
            held = std::make_shared<const Picture> (Picture { p, scale, offset, scaledTo (image (*p, 0, p->density), *p, scale, { 0.0f, offset }, p->density) });
            std::erase_if (pictures, [] (const auto& one) { return one.expired(); });
            pictures.push_back (held);
        }
    }
    const juce::Graphics::ScopedSaveState state (g);
    g.setOpacity (1.0f);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); // Pixel for pixel.
    g.drawImageTransformed (held->image, juce::AffineTransform::translation (0.0f, -offset).scaled (1.0f / scale));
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
        const auto left = op.position.x - (op.rightAligned ? width : op.leftAligned ? 0.0f : width * 0.5f);
        g.drawText (line, juce::Rectangle<float> { left, top, width, f.getHeight() },
            op.rightAligned ? juce::Justification::centredRight : op.leftAligned ? juce::Justification::centredLeft : juce::Justification::centred, false);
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
        case Op::Kind::image: // Rendered.
        case Op::Kind::lamp:
        case Op::Kind::vu:
            break;
    }
}
}
