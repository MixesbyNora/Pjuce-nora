#include "FrontPanel.h"
#include "BaParameters.h"
#include "CompressorParameters.h"
#include <stdexcept>

namespace
{
constexpr juce::uint32 panelColour = 0xff653820; // The brown the switch and knobs were rendered against.
constexpr auto sharedKnobs = 4;
}

FrontPanel::FrontPanel (juce::AudioProcessor& processorToUse) : processor (processorToUse)
{
    using AtlasArt::Control;
    const auto channel = [this] (const char* input, const char* threshold, const char* makeup, const char* attack, const char* release, const char* fbff)
    {
        addKnob (Control::secondaryKnob, input, "Input");
        addKnob (Control::mainKnob, threshold, "Threshold");
        addKnob (Control::mainKnob, makeup, "Makeup");
        addKnob (Control::secondaryKnob, attack, "Attack");
        addKnob (Control::secondaryKnob, release, "Release");
        addKnob (Control::secondaryKnob, fbff, "FB/FF");
    };
    channel ("input", "threshold", "makeup", "attack", "release", "fbff");
    channel ("input2", "threshold2", "makeup2", "attack2", "release2", "fbff2");

    addKnob (Control::secondaryKnob, CompressorParameters::releaseMod.id, "Release Mod");
    addKnob (Control::secondaryKnob, CompressorParameters::stereoLink.id, "Stereo Link");
    addKnob (Control::secondaryKnob, BaParameters::air.id, "AIR");
    addKnob (Control::secondaryKnob, BaParameters::mix.id, "Mix");

    // In signal-path order. The stage parameters are "Out" when on.
    addSwitch (BaParameters::inputXfrmOut.id, "In Xfrm", true);
    addSwitch (BaParameters::gainTubeOut.id, "Gain", true);
    addSwitch (BaParameters::ampTubeOut.id, "Amp", true);
    addSwitch (BaParameters::outputTubeOut.id, "Tube", true);
    addSwitch (BaParameters::xfrmOut.id, "Out Xfrm", true);
    addSwitch (CompressorParameters::controlLinkId, "Ctrl Link", false);
    addSwitch (BaParameters::ioLink.id, "IO Link", false);
    addSwitch (BaParameters::bypass.id, "Bypass", true);
}

juce::RangedAudioParameter& FrontPanel::parameter (const juce::String& id) const
{
    for (auto* candidate : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (candidate); ranged != nullptr && ranged->paramID == id)
            return *ranged;
    jassertfalse; // A control names a parameter the plugin doesn't have.
    throw std::invalid_argument ("Unknown parameter: " + id.toStdString());
}

void FrontPanel::addKnob (AtlasArt::Control art, const juce::String& id, const juce::String& label)
{
    auto& param = parameter (id);
    auto* knob = knobs.add (new AtlasKnob (art, label));
    if (const auto unit = param.getLabel(); unit.isNotEmpty())
        knob->setTextValueSuffix (" " + unit);
    addAndMakeVisible (knob);
    knobAttachments.add (new juce::SliderParameterAttachment (param, *knob));
}

void FrontPanel::addSwitch (const juce::String& id, const juce::String& label, bool upIsOff)
{
    auto* lever = switches.add (new AtlasSwitch (label, upIsOff ? "IN" : "ON", upIsOff ? "OUT" : "OFF", ! upIsOff));
    addAndMakeVisible (lever);
    switchAttachments.add (new juce::ButtonParameterAttachment (parameter (id), *lever));
    lever->snapToState();
}

juce::Rectangle<int> FrontPanel::channelArea (int channel) const noexcept
{
    const auto height = headerHeight + 2 * AtlasKnob::height;
    return { 0, 8 + channel * (height + 8), getWidth(), height };
}

void FrontPanel::paint (juce::Graphics& graphics)
{
    graphics.fillAll (juce::Colour (panelColour));
    graphics.setColour (juce::Colour (panelTextColour));
    graphics.setFont (juce::FontOptions (13.0f));
    for (int channel = 0; channel < 2; ++channel)
        graphics.drawText (channelNames[channel], channelArea (channel).removeFromTop (headerHeight).reduced (12, 0), juce::Justification::centredLeft);
}

void FrontPanel::resized()
{
    const auto placeRow = [] (juce::Rectangle<int> row, auto* const* controls, int count, int itemWidth, int itemHeight)
    {
        const auto column = row.getWidth() / count;
        for (int i = 0; i < count; ++i)
            controls[i]->setBounds (row.getX() + column * i + (column - itemWidth) / 2, row.getY(), itemWidth, itemHeight);
    };

    for (int channel = 0; channel < 2; ++channel)
    {
        auto area = channelArea (channel);
        area.removeFromTop (headerHeight);
        auto* const* first = knobs.begin() + channel * knobsPerChannel;
        placeRow (area.removeFromTop (AtlasKnob::height), first, knobsPerChannel / 2, AtlasKnob::width, AtlasKnob::height);
        placeRow (area, first + knobsPerChannel / 2, knobsPerChannel / 2, AtlasKnob::width, AtlasKnob::height);
    }

    auto rest = getLocalBounds().withTop (channelArea (1).getBottom() + 8);
    placeRow (rest.removeFromTop (AtlasKnob::height), knobs.begin() + 2 * knobsPerChannel, sharedKnobs, AtlasKnob::width, AtlasKnob::height);
    rest.removeFromTop (4);
    placeRow (rest, switches.begin(), switches.size(), AtlasSwitch::width, AtlasSwitch::height);
}

void FrontPanel::setChannelNames (const juce::String& first, const juce::String& second)
{
    if (first == channelNames[0] && second == channelNames[1])
        return;
    channelNames[0] = first;
    channelNames[1] = second;
    repaint();
}
