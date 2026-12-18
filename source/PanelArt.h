#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The analog front panel's art and layout, from Codex's production export
// (docs/ui/Front-Panel-Production-Export-v01-Brief.md). runtime-manifest.json
// describes every image; panel-layout.json places every image, dot, line and word,
// in logical pixels on a 1320 x 672 canvas. Each image comes at 1x and 2x.
namespace PanelArt
{
inline const juce::Colour ivory { 0xffe8dcc0 }, amber { 0xffe5a652 }, dim { 0xff7a6d59 }, lampOff { 0xff353024 };

struct Resource
{
    juce::String id;
    int columns = 1, frameCount = 1;
    juce::Point<float> logicalCell, centreOffset;
    std::array<juce::String, 2> files;           // 1x, 2x
    std::array<juce::Point<int>, 2> cellPixels;  // 1x, 2x
    juce::Rectangle<float> hitRect;              // In the logical cell; empty if none.
    float hitRadius = 0.0f;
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
    bool rightAligned = false;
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
    const Resource* resource (const juce::String& id) const;
    const ControlSpec* control (const juce::String& id) const;
    const std::vector<Op>& scene() const noexcept { return ops; }
    const juce::var& layout() const noexcept { return layoutJson; }

    // The decoded image for a density (1 or 2), decoded the first time it is asked for.
    const juce::Image& image (const Resource&, int density);
    // Draws one frame of a resource with its logical cell centred at `centre`.
    void draw (juce::Graphics&, const juce::String& resourceId, int frame, juce::Point<float> centre, float opacity = 1.0f);
    // A text op in its own colour, or in another (lit and dimmed captions).
    void drawText (juce::Graphics& g, const Op& op) const { drawText (g, op, op.colour); }
    void drawText (juce::Graphics&, const Op&, juce::Colour) const;
    // Text, dots, lines and lamps; images are drawn by the controls.
    void drawShape (juce::Graphics&, const Op&) const;
    juce::Font font (float size) const;

    // Knob frame for an angle clockwise from up, over the knobs' -135 to +135 travel.
    static int frameForDegrees (float degrees) noexcept;

private:
    std::vector<Resource> resources;
    std::vector<ControlSpec> controls;
    std::vector<Op> ops;
    juce::var layoutJson;
    juce::Point<int> canvasSize { 1320, 672 };
    std::map<juce::String, std::array<juce::Image, 2>> images;
    juce::Typeface::Ptr typeface;
};

// 2 when the context draws to a high-density display, else 1.
int densityFor (juce::Graphics&) noexcept;
}
