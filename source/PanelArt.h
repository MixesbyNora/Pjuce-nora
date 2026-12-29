#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The analog front panel's art and layout (docs/ui/Front-Panel-Studio.md). The art is
// one picture of the whole panel plus, for everything that moves or lights, crops of the
// same scene that lie over it exactly: panel-parts.json lists them. panel-layout.json
// holds the scales, the words and where each control sits, in logical pixels on a
// 1320 x 672 canvas. The fold-out panels' pictures lie below it, both open.
namespace PanelArt
{
inline const juce::Colour ivory { 0xffe8dcc0 }, amber { 0xffe5a652 }, dim { 0xff7a6d59 }, red { 0xffff5a3c };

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
    bool fixed = false;         // Keeps its place on the unit; pop-ups and the needle don't.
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

Op opFrom (const juce::var&); // As the layout has it.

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
    // whose top left is at `origin` on the canvas. A fold-out with none above it lies higher
    // on the panel than on the canvas: `moved` is by how much.
    void draw (juce::Graphics&, const juce::String& partId, int frame, juce::Point<int> origin, float opacity = 1.0f, juce::Point<int> moved = {});
    // At a window size between the art's own, whatever has a fixed place on the panel is
    // scaled once and then drawn pixel for pixel: the system redraws nearly the whole window
    // whenever two meters move, and scaling it all each time takes ten times as long.

    // One of the panels' own pictures, scaled for a window. Whoever shows it holds it, so a
    // size goes when no window has it any more, and windows of the same size share one.
    struct Picture
    {
        const Part* part;
        float scale, offset; // The offset is where it starts within a pixel, downward.
        juce::Image image;
    };
    // For a component that lies at `place` on the front panel.
    void drawPicture (juce::Graphics&, const juce::String& partId, juce::Point<int> place, std::shared_ptr<const Picture>& held);
    int picturesHeld() const;
    // The moving and lit art, beside the panels' own pictures. At 2x one paint of
    // everything needs about 12 MB, at 3x (150 % on a high-density screen) 30, and the inside
    // view with everything lit nearly 70; the rest is for a second window at another size,
    // and a knob's positions while it turns.
    std::size_t cachedBytes() const noexcept { return cacheBytes; }
    static constexpr std::size_t cacheLimitBytes = 96 * 1024 * 1024;
    int framesDecoded() const noexcept { return decoded; }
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
        float scale; // Of one scaled for the window, else 0.
        juce::Point<float> offset; // Then where it starts within its first pixel.
        juce::Image image;
        std::size_t bytes;
    };

    const Part::Frame& nearest (const Part&, int number) const;
    juce::Image decode (const Part&, const Part::Frame&, int density);
    const juce::Image* recall (const Part&, int frame, int density, float scale = 0.0f, juce::Point<float> offset = {});
    juce::Image remember (const Part&, int frame, int density, juce::Image, float scale = 0.0f, juce::Point<float> offset = {});
    juce::Image scaledImage (const Part&, int number, float scale, juce::Point<float> offset);

    std::vector<Part> parts;
    std::vector<std::weak_ptr<const Picture>> pictures;
    int decoded = 0;
    std::vector<juce::Point<float>> needlePivots;
    std::list<Cached> cache; // Most recent first.
    std::size_t cacheBytes = 0;
    std::vector<ControlSpec> controls;
    std::vector<Op> ops;
    juce::var layoutJson;
    juce::Point<int> canvasSize { 1320, 672 };
    juce::Typeface::Ptr typeface;
};

// 2 when the context draws more than one pixel per logical pixel, else 1.
int densityFor (juce::Graphics&) noexcept;
// Whether the art of that density lands on the screen pixel for pixel.
bool isPixelForPixel (juce::Graphics&) noexcept;
}
