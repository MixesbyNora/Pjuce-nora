#pragma once

#include "PanelControls.h"
#include "PluginProcessor.h"
#include "dsp/SidechainEqFilter.h"

// The two panels that fold out below the unit (docs/ui/Fold-Out-Panels.md). Their plates,
// keys and knobs are pictures like the rest of the panel; the traces, the curve, its dots
// and the readouts are drawn live over them.

// The Compression Visualizer: 30 seconds of input, output and gain reduction, scrolling.
class VisualizerPanel : public juce::Component
{
public:
    VisualizerPanel (PanelArt::Library&, PluginProcessor&);
    ~VisualizerPanel() override;

    // Shows what has been heard since. The panel's timer calls it.
    void update();
    enum View { both, first, second };
    int getView() const noexcept { return view; }
    void setView (int);
    PanelButton& key (int index) const { return *keys[index]; }
    // The threshold lines on show: each one's name and height on the panel.
    std::vector<std::pair<juce::String, float>> thresholdLines() const;
    // What the detector hears has its own trace while a sidechain filter is on.
    bool isSidechainShown() const noexcept { return sidechainShown; }
    void paint (juce::Graphics&) override;

private:
    class Graph;
    juce::Rectangle<int> legendArea() const;
    PanelArt::Library& art;
    std::shared_ptr<const PanelArt::Library::Picture> background; // At this window's size.
    PluginProcessor& processor;
    juce::OwnedArray<PanelButton> keys;
    std::unique_ptr<Graph> graph;
    int view = both;
    bool sidechainShown = false;
};

// The sidechain EQ: the filter's dropdown, the channel keys and their link, the curve with
// a dot per band, and the selected band's controls.
class SidechainEqPanel : public juce::Component
{
public:
    // The dropdown's list opens above the panel, so whoever holds the panel holds it too.
    SidechainEqPanel (PanelArt::Library&, PluginProcessor&, std::function<void()> onDropdown);
    ~SidechainEqPanel() override;

    // Follows the parameters. The panel's timer calls it.
    void update();
    void setMenuOpen (bool);

    // The channel on screen, 0 or 1: always 0 while linked.
    int shownChannel() const noexcept;
    int filterPosition() const noexcept;
    // From the dropdown: for the channel on screen, or both while linked.
    void chooseFilter (int position);
    int selectedBand() const noexcept { return static_cast<int> (selected); }
    void selectBand (std::size_t);
    void switchBand (std::size_t, bool on);

    PanelButton* findKey (const juce::String& id) const;
    PanelKnob& knob (SidechainEq::Field) const;
    juce::String readout (SidechainEq::Field) const;
    juce::Component& graphArea() const;
    // Where a band's dot is, on the graph's component.
    juce::Point<float> dotPosition (std::size_t band) const;
    void paint (juce::Graphics&) override;

private:
    class Graph;
    class BandKey;
    // Everything the panel shows; it redraws when this changes.
    struct State
    {
        SidechainEq::Settings settings {};
        int position = -1, channel = 0;
        bool linked = true;
        double rate = 0.0;
        bool isUser() const noexcept { return position == SidechainEq::userMode; }
    };
    PanelButton& addKey (std::unique_ptr<PanelButton>);
    juce::RangedAudioParameter& parameter (std::size_t band, SidechainEq::Field) const;
    void setField (std::size_t band, SidechainEq::Field, float value);
    void resetBand (std::size_t);
    void attachKnobs();
    bool isActive (SidechainEq::Field) const noexcept;
    juce::Rectangle<int> readoutArea (std::size_t index) const;

    PanelArt::Library& art;
    std::shared_ptr<const PanelArt::Library::Picture> background; // At this window's size.
    PluginProcessor& processor;
    juce::OwnedArray<PanelButton> keys;
    juce::OwnedArray<PanelPatch> dimCaptions;
    std::array<std::unique_ptr<PanelKnob>, 3> knobs;
    std::array<std::unique_ptr<DialAttachment>, 3> dials;
    std::unique_ptr<Graph> graph;
    State state;
    std::array<juce::String, 3> readouts;
    std::size_t selected = 1;
    int channel = 0;
};
