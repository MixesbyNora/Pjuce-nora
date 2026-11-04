#include "AtlasArt.h"
#include <BinaryData.h>

namespace AtlasArt
{
namespace
{
    struct Resource
    {
        const char* data;
        int size;
    };

    constexpr int densityIndex (int density) noexcept { return density > 1 ? 1 : 0; }

    Resource controlResource (Control control, int density) noexcept
    {
        const auto retina = density > 1;
        switch (control)
        {
            case Control::mainKnob:
                return retina ? Resource { BinaryData::knob_main_2x_png, BinaryData::knob_main_2x_pngSize }
                              : Resource { BinaryData::knob_main_1x_png, BinaryData::knob_main_1x_pngSize };
            case Control::secondaryKnob:
                return retina ? Resource { BinaryData::knob_secondary_2x_png, BinaryData::knob_secondary_2x_pngSize }
                              : Resource { BinaryData::knob_secondary_1x_png, BinaryData::knob_secondary_1x_pngSize };
            case Control::recessedSwitch:
            default:
                return retina ? Resource { BinaryData::switch_recessed_2x_png, BinaryData::switch_recessed_2x_pngSize }
                              : Resource { BinaryData::switch_recessed_1x_png, BinaryData::switch_recessed_1x_pngSize };
        }
    }

    Resource shadowResource (Control control, int density) noexcept
    {
        const auto retina = density > 1;
        switch (control)
        {
            case Control::mainKnob:
                return retina ? Resource { BinaryData::knob_main_shadow_2x_png, BinaryData::knob_main_shadow_2x_pngSize }
                              : Resource { BinaryData::knob_main_shadow_1x_png, BinaryData::knob_main_shadow_1x_pngSize };
            case Control::secondaryKnob:
                return retina ? Resource { BinaryData::knob_secondary_shadow_2x_png, BinaryData::knob_secondary_shadow_2x_pngSize }
                              : Resource { BinaryData::knob_secondary_shadow_1x_png, BinaryData::knob_secondary_shadow_1x_pngSize };
            case Control::recessedSwitch:
            default:
                return retina ? Resource { BinaryData::switch_recessed_shadow_2x_png, BinaryData::switch_recessed_shadow_2x_pngSize }
                              : Resource { BinaryData::switch_recessed_shadow_1x_png, BinaryData::switch_recessed_shadow_1x_pngSize };
        }
    }

    const juce::Image& load (juce::Image& image, Resource resource)
    {
        if (image.isNull())
            image = juce::ImageFileFormat::loadFrom (resource.data, static_cast<std::size_t> (resource.size));
        return image;
    }

    const Layout& layoutFor (Control control) noexcept
    {
        return control == Control::recessedSwitch ? switchLayout : knobLayout;
    }

    void drawCell (juce::Graphics& graphics, const juce::Image& atlas, const Layout& layout, int frame, int density, juce::Point<float> offset)
    {
        graphics.drawImageTransformed (atlas.getClippedImage (cellBounds (layout, frame, density)),
            juce::AffineTransform::scale (1.0f / static_cast<float> (density)).translated (offset));
    }
}

const juce::Image& Library::control (Control which, int density)
{
    return load (controls[static_cast<std::size_t> (which)][static_cast<std::size_t> (densityIndex (density))], controlResource (which, density));
}

const juce::Image& Library::shadow (Control which, int density)
{
    return load (shadows[static_cast<std::size_t> (which)][static_cast<std::size_t> (densityIndex (density))], shadowResource (which, density));
}

void Library::draw (juce::Graphics& graphics, Control which, int frame)
{
    const auto density = graphics.getInternalContext().getPhysicalPixelScaleFactor() > 1.01f ? 2 : 1;
    const auto& layout = layoutFor (which);
    graphics.setOpacity (1.0f);
    graphics.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    if (which == Control::mainKnob)
    {
        // One centred footprint, moved along the secondary knob's lower-right offset
        // (2, 3 px at 2x) so both knobs read as lit by the same light.
        const auto offset = density > 1 ? juce::Point<float> { 1.0f, 1.5f } : juce::Point<float> { 1.0f, 2.0f };
        drawCell (graphics, shadow (which, density), singleCellKnobShadow, 0, density, offset);
    }
    else
    {
        drawCell (graphics, shadow (which, density), layout, frame, density, {});
    }
    drawCell (graphics, control (which, density), layout, frame, density, {});
}
}
