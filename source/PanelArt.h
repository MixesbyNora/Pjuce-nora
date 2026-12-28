#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The analog front panel's art and layout (docs/ui/Front-Panel-Studio.md). The art is
// one picture of the whole panel plus, for everything that moves or lights, crops of the
// same scene that lie over it exactly: panel-parts.json lists them. panel-layout.json
// holds the scales, the words and where each control sits, in logical pixels on a
// 1320 x 672 canvas. The fold-out panels' pictures lie below it, both open.
namespace PanelArt
{
inline const juce::Colour ivory { 0xffe8dcc0 }, amber { 0xffe5a652 }, dim { 0xff7a6d59 };

// Something the panel shows in more than one state: a dial in its positions, a lamp lit.
struct Part
{
    struct Frame { int number = 0, offset = 0, size = 0; };

    juce::String id;
    juce::Rectangle<int> bounds; // On the canvas.
    int density = 2;             // Pixels per logical pixel.
    std::vector<Frame> frames;   // In rising order of number.
    // Its soft edge, in logical pixels: a circle or the rectangle, fading over `feather`.
    float circle = 0.0f, feather = 0.0f, corner = 0.0f;
    const char* data = nullptr; // The embedded file.
};

// One drawing step of the layout's default scene, in canvas coordinates.
struct Op
{
    enum class Kind { image, text, circle, polyline, lamp, vu };
    Kind kind = Kind::image;
    juce::String control, resource, text;
    int frame = 0;
    juce::Point<float> position; // centre, or a text's anchor
    float size = 0.0f, radius = 0.0f, width = 1.0f, rotation = 0.0f;
    juce::Colour colour;
    bool rightAligned = false, leftAligned = false;
    std::vector<juce::Point<float>> points;
};

// A printed scale position: the value written there and the dial angle that points at it.
struct ScalePoint
{
    juce::var value;
    float degrees = 0.0f;
    int frame = -1; // Set for detented controls.
};

struct ControlSpec
{
    juce::String id, art, label;
    juce::Point<float> centre;
    std::vector<ScalePoint> scale;
    float hitRadius = 0.0f; // 0 when the control has no circular hit area.
};

class Library
{
public:
    Library();

    juce::Point<int> canvas() const noexcept { return canvasSize; }
    const Part* part (const juce::String& id) const;
    const ControlSpec* control (const juce::String& id) const;
    const std::vector<Op>& scene() const noexcept { return ops; }
    const juce::var& layout() const noexcept { return layoutJson; }

    // One frame, decoded when first asked for, at 1 or 2 pixels per logical pixel (4 for
    // the needle). Recent frames are kept, up to a fixed amount of memory.
    juce::Image image (const Part&, int frame, int density);
    // Draws the frame nearest to `frame` where it belongs on the canvas, for a component
    // whose top left is at `origin` on the canvas.
    void draw (juce::Graphics&, const juce::String& partId, int frame, juce::Point<int> origin, float opacity = 1.0f);
    // The moving and lit art, beside the panels' own pictures. At 2x one paint of
    // everything needs about 12 MB; the rest keeps a knob's positions while it turns.
    std::size_t cachedBytes() const noexcept { return cacheBytes; }
    static constexpr std::size_t cacheLimitBytes = 32 * 1024 * 1024;
    // A text op in its own colour, or in another (lit and dimmed captions).
    void drawText (juce::Graphics& g, const Op& op) const { drawText (g, op, op.colour); }
    void drawText (juce::Graphics&, const Op&, juce::Colour) const;
    // Text, dots and lines.
    void drawShape (juce::Graphics&, const Op&) const;
    juce::Font font (float size) const;
    // Where a meter's needle turns, on the canvas.
    juce::Point<float> needlePivot (int channel) const { return needlePivots.at (static_cast<std::size_t> (channel)); }

    // Knob frame for an angle clockwise from up, over the knobs' -135 to +135 travel.
    static int frameForDegrees (float degrees) noexcept;

private:
    struct Cached
    {
        const Part* part;
        int frame, density;
        juce::Image image;
        std::size_t bytes;
    };

    std::vector<Part> parts;
    std::vector<juce::Point<float>> needlePivots;
    std::list<Cached> cache; // Most recent first.
    std::size_t cacheBytes = 0;
    std::vector<ControlSpec> controls;
    std::vector<Op> ops;
    juce::var layoutJson;
    juce::Point<int> canvasSize { 1320, 672 };
    juce::Typeface::Ptr typeface;
};

// 2 when the context draws to a high-density display, else 1.
int densityFor (juce::Graphics&) noexcept;
}
