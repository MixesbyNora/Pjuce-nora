#pragma once

#include "AtlasArt.h"

// Sits under the art: a knob's name, or its value while the mouse is over it.
inline constexpr juce::uint32 panelTextColour = 0xffe8dcc6;

// A rendered knob. It stays a juce::Slider, so dragging, the wheel, double-click to
// default, gestures and accessibility all work as they do on any JUCE control.
class AtlasKnob : public juce::Slider
{
public:
    static constexpr int cellHeight = AtlasArt::knobLayout.logicalCell, width = cellHeight, labelHeight = 14, height = 104;

    AtlasKnob (AtlasArt::Control, const juce::String& label);

    int currentFrame();
    bool hitTest (int x, int y) override;

protected:
    void paint (juce::Graphics&) override;

private:
    juce::SharedResourcePointer<AtlasArt::Library> library;
    AtlasArt::Control art;
    juce::String labelText;
    float hitRadius;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtlasKnob)
};

// A rendered recessed switch. The lever takes a short throw between its two positions.
class AtlasSwitch : public juce::Button, private juce::Timer
{
public:
    static constexpr int width = 54, height = 86;

    // upIsOn: whether the lever is up when the toggle is on. Stage switches are the other
    // way round from their parameters, which are "Out" when on, so up means in circuit.
    AtlasSwitch (const juce::String& label, const juce::String& upText, const juce::String& downText, bool upIsOn);
    ~AtlasSwitch() override;

    // Puts the lever at the toggle's position without a throw.
    void snapToState();
    int restingFrame() const noexcept;
    int currentFrame() const noexcept { return juce::roundToInt (leverPosition); }
    bool hitTest (int x, int y) override;

protected:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void buttonStateChanged() override;

private:
    void timerCallback() override;

    juce::SharedResourcePointer<AtlasArt::Library> library;
    juce::String labelText, upLabel, downLabel;
    bool upMeansOn;
    double leverPosition = AtlasArt::switchUpFrame;
    double lastTickMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtlasSwitch)
};
