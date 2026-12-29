#pragma once

#include "FoldOutPanels.h"
#include "InsidePanel.h"
#include "PanelControls.h"
#include "MeterBallistics.h"
#include "PluginProcessor.h"
#include "TallMeters.h"

// The analog skin's front panel: the picture of the whole unit, with every control and
// display laid over its own place in it (PanelArt.h).
// The meter switches' views and which panels are open are no parameters: they are kept in the
// session's panel settings.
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
    PanelPatch* findPatch (const juce::String& part) const;
    VuDisplay& vu (int channel) const { return *vus[static_cast<std::size_t> (channel)]; }
    TubeDisplay& tube (int channel) const { return *tubes[static_cast<std::size_t> (channel)]; }
    SaturationLed& saturationLed (int channel) const { return *leds[static_cast<std::size_t> (channel)]; }
    LedBay& ledBay() const { return *bay; }
    // The meter strip's + key opens it taller, with numbers and gain reduction.
    bool areMetersTall() const;
    void setMetersTall (bool);
    TallMeters& getTallMeters() const { return *tallMeters; }
    juce::String channelName (int channel) const;
    bool stereoLinkActive() const noexcept { return stereoActive; }
    int meterSource (int channel) const;
    juce::Component* openPopover() const;
    // The value over a trim while it is moved.
    ValueTag& getValueTag() const { return *valueTag; }

    // The panels that fold out below; the PANELS menu's rows, in its order. Hidden, they
    // are gone and the front panel is shorter.
    enum class FoldOut { visualizer, sidechainEq };
    bool isPanelVisible (FoldOut) const;
    void setPanelVisible (FoldOut, bool);
    VisualizerPanel& getVisualizer() const { return *visualizer; }
    SidechainEqPanel& getSidechainEq() const { return *sidechainEq; }

    // The parts picker, in place of the controls; the PANELS menu's INSIDE section opens it.
    bool isInsideVisible() const;
    void setInsideVisible (bool);
    InsidePanel& getInside() const { return *inside; }

private:
    class ValuePopover;

    void timerCallback() override { updateDisplays(); }
    juce::RangedAudioParameter& parameter (const juce::String& id) const;
    void addKnob (const juce::String& id, const juce::String& parameterId, std::function<float (float)> display = {});
    void addFilterKnob (int channel);
    void arrangePanels();
    void showInsideOrControls();
    void toggleMenu (PanelMenu&);
    void closeMenus();
    void addValueTag (const juce::String& id, const juce::String& parameterId);
    void addParameterToggle (const juce::String& id, const juce::String& parameterId);
    void addMeterSwitches (int channel);
    PanelButton& addButton (const juce::String& id);
    PanelPatch& addPatch (const juce::String& part);
    void showPatch (const juce::String& part, bool);
    void addTopBar();
    void togglePopover (PanelButton&, const juce::String& parameterId, const juce::String& title);
    void setMeterSource (int channel, int source);
    int savedMeterSource (int channel) const;
    bool isControlLinked() const;

    PluginProcessor& processor;
    juce::SharedResourcePointer<PanelArt::Library> art;
    std::shared_ptr<const PanelArt::Library::Picture> background; // At this window's size.
    juce::OwnedArray<PanelKnob> knobs;
    juce::OwnedArray<DialAttachment> dials;
    juce::OwnedArray<PanelToggle> toggles;
    juce::OwnedArray<juce::ButtonParameterAttachment> toggleAttachments;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> offAttachments;
    juce::OwnedArray<PanelButton> buttons;
    std::array<std::unique_ptr<VuDisplay>, 2> vus;
    std::array<std::unique_ptr<TubeDisplay>, 2> tubes;
    std::array<std::unique_ptr<SaturationLed>, 2> leds;
    std::unique_ptr<LedBay> bay;
    std::unique_ptr<TallMeters> tallMeters;
    juce::OwnedArray<PanelPatch> patches;
    std::unique_ptr<ValuePopover> popover;
    std::unique_ptr<ValueTag> valueTag;
    std::unique_ptr<PanelMenu> menu, panelsMenu, eqMenu;
    std::unique_ptr<VisualizerPanel> visualizer;
    std::unique_ptr<SidechainEqPanel> sidechainEq;
    std::unique_ptr<InsidePanel> inside;
    juce::Point<int> eqMenuOffset;
    std::array<PanelKnob*, 2> filterKnobs {};

    // Meter ballistics, per channel or LED row.
    std::array<VuNeedle, 2> needles;
    std::array<float, 2> heat {};
    std::array<float, 4> ledDb { -100.0f, -100.0f, -100.0f, -100.0f };
    std::array<float, 4> levelsDb = ledDb; // The latest block's, at least.
    std::uint32_t blocksSeen = 0;
    double lastUpdateMs = 0.0, lastBlockMs = 0.0, peaksCountFromMs = 0.0;
    bool wasBypassed = false;
    bool midSide = false, stereoActive = false;
    std::array<int, 2> sources {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FrontPanel)
};
