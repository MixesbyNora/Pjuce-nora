#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The rendered control art in assets/ui (docs/ui/runtime-manifest.json has the full
// description). Frames sit in grid atlases, left to right then top to bottom, and each
// control comes at 1x and 2x so neither Retina nor standard displays get resampled art.
namespace AtlasArt
{
struct Layout
{
    int logicalCell; // Cell size in component pixels.
    int columns;
    int frameCount;

    constexpr int rows() const noexcept { return (frameCount + columns - 1) / columns; }
};

inline constexpr Layout knobLayout { 96, 13, 129 };
inline constexpr Layout switchLayout { 64, 3, 9 };
inline constexpr Layout singleCellKnobShadow { 96, 1, 1 };
inline constexpr int switchUpFrame = 0, switchDownFrame = 8;

enum class Control
{
    mainKnob,
    secondaryKnob,
    recessedSwitch
};

// A value's position along the control's travel, 0 to 1, as a frame.
constexpr int frameForProportion (double proportion, int frameCount) noexcept
{
    const auto clamped = proportion < 0.0 ? 0.0 : (proportion > 1.0 ? 1.0 : proportion);
    return static_cast<int> (clamped * (frameCount - 1) + 0.5);
}

// Where a frame sits in an atlas of the given density, in atlas pixels.
inline juce::Rectangle<int> cellBounds (const Layout& layout, int frame, int density) noexcept
{
    const auto cell = layout.logicalCell * density;
    return { (frame % layout.columns) * cell, (frame / layout.columns) * cell, cell, cell };
}

// The decoded atlases, one per density, each decoded the first time it is used so a
// session on one kind of display never holds the other. Message thread only.
//
// Keep a juce::SharedResourcePointer<Library> as a member of whatever draws: the library
// is deleted with its last pointer, so a local one would decode the PNGs for every draw.
class Library
{
public:
    // Draws the shadow, then the control, with the cell's top-left corner at the origin.
    void draw (juce::Graphics&, Control, int frame);

    // density is 1 or 2.
    const juce::Image& control (Control, int density);
    const juce::Image& shadow (Control, int density);

private:
    using Images = std::array<std::array<juce::Image, 2>, 3>;
    Images controls, shadows;
};
}
