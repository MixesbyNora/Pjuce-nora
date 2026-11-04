#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AtlasControls.h"

// The analog skin's controls so far: both channels' compressor knobs, the shared
// knobs and the stage switches. It only attaches to parameters, so it holds no
// behaviour of its own. Anything without art yet stays in the All parameters view.
class FrontPanel : public juce::Component
{
public:
    explicit FrontPanel (juce::AudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    // Left/Right, or Mid/Side in the M/S channel modes.
    void setChannelNames (const juce::String& first, const juce::String& second);

    const juce::OwnedArray<AtlasKnob>& getKnobs() const noexcept { return knobs; }
    const juce::OwnedArray<AtlasSwitch>& getSwitches() const noexcept { return switches; }

private:
    static constexpr int knobsPerChannel = 6, headerHeight = 20;

    juce::RangedAudioParameter& parameter (const juce::String& id) const;
    void addKnob (AtlasArt::Control, const juce::String& id, const juce::String& label);
    void addSwitch (const juce::String& id, const juce::String& label, bool upIsOff);
    juce::Rectangle<int> channelArea (int channel) const noexcept;

    juce::AudioProcessor& processor;
    juce::OwnedArray<AtlasKnob> knobs;
    juce::OwnedArray<juce::SliderParameterAttachment> knobAttachments;
    juce::OwnedArray<AtlasSwitch> switches;
    juce::OwnedArray<juce::ButtonParameterAttachment> switchAttachments;
    juce::String channelNames[2] { "Left", "Right" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FrontPanel)
};
