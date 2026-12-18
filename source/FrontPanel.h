#pragma once

#include "PanelControls.h"
#include "PluginProcessor.h"

// The analog skin's front panel, built from panel-layout.json: the panel base, every
// control and display where the layout puts it, and the printed legends over them.
// Controls with no parameter yet (DC Threshold, the three mix knobs, oversampling,
// the meter switches) keep their position in the session's panel settings until
// their processing exists.
class FrontPanel : public juce::Component, private juce::Timer
{
public:
    explicit FrontPanel (PluginProcessor&);
    ~FrontPanel() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    // Reads levels, gain reduction and parameters into the displays. The timer calls
    // it; tests call it directly.
    void updateDisplays();

    PanelKnob* findKnob (const juce::String& id) const;
    PanelToggle* findToggle (const juce::String& id) const;
    PanelButton* findButton (const juce::String& id) const;
    VuDisplay& vu (int channel) const { return *vus[static_cast<std::size_t> (channel)]; }
    TubeDisplay& tube (int channel) const { return *tubes[static_cast<std::size_t> (channel)]; }
    SaturationLed& saturationLed (int channel) const { return *leds[static_cast<std::size_t> (channel)]; }
    LedBay& ledBay() const { return *bay; }
    juce::String channelName (int channel) const;
    bool stereoLinkActive() const noexcept { return stereoActive; }
    int meterSource (int channel) const;
    juce::Component* openPopover() const;

private:
    class Legends;
    class ValuePopover;
    class OversamplingMenu;

    void timerCallback() override { updateDisplays(); }
    juce::RangedAudioParameter& parameter (const juce::String& id) const;
    void addKnob (const juce::String& id, const juce::String& parameterId, std::function<float (float)> display = {});
    void addSettingKnob (const juce::String& id, double defaultDial);
    void addParameterToggle (const juce::String& id, const juce::String& parameterId);
    void addMeterSwitches (int channel);
    PanelButton& addButton (const juce::String& id, const juce::String& style, juce::Point<float> centre);
    void addTopBar();
    void togglePopover (PanelButton&, const juce::String& parameterId, const juce::String& title);
    void setMeterSource (int channel, int source);
    juce::Point<float> imageCentre (const juce::String& control) const;
    PanelArt::Op transformDynamic (const PanelArt::Op&) const;

    PluginProcessor& processor;
    juce::SharedResourcePointer<PanelArt::Library> art;
    juce::OwnedArray<PanelKnob> knobs;
    juce::OwnedArray<DialAttachment> dials;
    juce::OwnedArray<PanelToggle> toggles;
    juce::OwnedArray<juce::ButtonParameterAttachment> toggleAttachments;
    juce::OwnedArray<PanelButton> buttons;
    std::array<std::unique_ptr<VuDisplay>, 2> vus;
    std::array<std::unique_ptr<TubeDisplay>, 2> tubes;
    std::array<std::unique_ptr<SaturationLed>, 2> leds;
    std::unique_ptr<LedBay> bay;
    std::unique_ptr<Legends> staticLegends, dynamicLegends;
    std::unique_ptr<ValuePopover> popover;
    std::unique_ptr<OversamplingMenu> menu;

    // Meter ballistics, per channel or LED row.
    std::array<float, 2> vuReading { -20.0f, -20.0f }, heat {};
    std::array<float, 4> ledDb { -100.0f, -100.0f, -100.0f, -100.0f };
    double lastUpdateMs = 0.0;
    bool midSide = false, stereoActive = false;
    std::array<int, 2> sources {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FrontPanel)
};
