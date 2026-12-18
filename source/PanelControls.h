#pragma once

#include "PanelArt.h"
#include <juce_audio_processors/juce_audio_processors.h>

// The front panel's pieces. Each sits on the canvas where panel-layout.json puts it
// and draws its own art; the panel draws the printed legends around them.

// A knob from a 129-frame atlas. Its value is the dial position, 0 to 1 along the
// travel; a DialAttachment turns that into the parameter's value, so a printed
// scale (log, reversed or detented) reads true under the pointer.
class PanelKnob : public juce::Slider
{
public:
    PanelKnob (PanelArt::Library&, const juce::String& id, const juce::String& resource, const juce::String& shadow, juce::Point<float> centre);

    // Stepped controls: one frame per position; the value becomes index / (count - 1).
    void setDetentFrames (std::vector<int> frames);
    int currentFrame() const;
    juce::Point<float> centreOnPanel() const noexcept { return centre; }

    bool hitTest (int x, int y) override;
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    juce::String resource, shadow;
    juce::Point<float> centre;
    float hitRadius = 30.0f;
    std::vector<int> detentFrames;
};

// Turns a PanelKnob's dial position into a parameter value along a printed scale.
class DialAttachment : private juce::Slider::Listener
{
public:
    using Mapping = std::function<float (double dial)>;
    using Inverse = std::function<double (float value)>;

    DialAttachment (juce::RangedAudioParameter&, PanelKnob&, Mapping toValue, Inverse toDial);
    ~DialAttachment() override;

    // Builds the mapping from the layout's scale for a control: detents for a choice,
    // the printed values for a numeric scale (log when it spans a decade or more),
    // or the parameter's whole range when nothing is printed. `display` turns a
    // printed value into the parameter's (Threshold's 0-10 dial into dB).
    static std::unique_ptr<DialAttachment> forScale (juce::RangedAudioParameter&, PanelKnob&, const PanelArt::ControlSpec&,
        std::function<float (float printed)> display = {});

private:
    void sliderValueChanged (juce::Slider*) override;
    void sliderDragStarted (juce::Slider*) override;
    void sliderDragEnded (juce::Slider*) override;
    void setDial (float value);

    PanelKnob& knob;
    Mapping toValue;
    Inverse toDial;
    juce::ParameterAttachment attachment;
    bool updating = false;
};

// A toggle from a 9-frame atlas (frame 0 UP, 8 DOWN), with a short throw.
class PanelToggle : public juce::Button, private juce::Timer
{
public:
    PanelToggle (PanelArt::Library&, const juce::String& id, const juce::String& resource, juce::Point<float> centre, bool upWhenOn);
    ~PanelToggle() override;

    void snapToState();
    int restingFrame() const noexcept;
    int currentFrame() const noexcept { return juce::roundToInt (position); }
    bool hitTest (int x, int y) override;

protected:
    void paintButton (juce::Graphics&, bool, bool) override;
    void buttonStateChanged() override;

private:
    void timerCallback() override;

    PanelArt::Library& art;
    juce::String resource;
    juce::Point<float> centre;
    bool upWhenOn;
    double position = 8.0, lastTickMs = 0.0;
};

// A top-bar or rail button: an off, on and hover skin, with its caption on top.
// Lit is set by the panel, since a button can be lit by its value (IN away from
// 0 dB) as well as by its own state.
class PanelButton : public juce::Button
{
public:
    PanelButton (PanelArt::Library&, const juce::String& id, const juce::String& style, juce::Point<float> centre);

    void setLit (bool);
    bool isLit() const noexcept { return lit; }
    // The caption ops this button draws, and an optional replacement text.
    void addCaption (const PanelArt::Op&);
    void setCaptionText (const juce::String&);

protected:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    PanelArt::Library& art;
    juce::String style;
    juce::Point<float> centre;
    std::vector<PanelArt::Op> captions;
    bool lit = false;
};

// The original black-face VU: housing, print, a needle rotated about its pivot and
// clipped to the window, then the glass.
class VuDisplay : public juce::Component
{
public:
    VuDisplay (PanelArt::Library&, juce::Point<float> centre);
    // VU reading in dB, -20 to +3 on the print; lower readings rest on the stop.
    void setReading (float vu);
    float needleDegrees() const noexcept { return degrees; }
    void setLit (bool);
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    std::vector<std::pair<float, float>> printScale; // (VU dB, degrees clockwise from up)
    juce::Point<float> pivot;
    float restDegrees = -57.0f, degrees = -57.0f;
    bool lit = true;
};

// The tube window: the base, with the glow faded in by gain reduction.
class TubeDisplay : public juce::Component
{
public:
    TubeDisplay (PanelArt::Library&, juce::Point<float> centre);
    void setGlow (float amount);
    float getGlow() const noexcept { return glow; }
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    float glow = 0.0f;
};

// The saturation LED: unlit, then green, orange and red as the stages are hit harder.
class SaturationLed : public juce::Component
{
public:
    SaturationLed (PanelArt::Library&, juce::Point<float> centre);
    // 0 unlit, 1 green, 2 orange, 3 red, with crossfades between.
    void setHeat (float amount);
    float getHeat() const noexcept { return heat; }
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    float heat = 0.0f;
};

// The LED meter bay: four rows (IN L, IN R, OUT L, OUT R) of segments.
class LedBay : public juce::Component
{
public:
    LedBay (PanelArt::Library&, const std::vector<PanelArt::Op>& segments);
    void setLevels (std::array<float, 4> dbfs);
    int litSegments (int row) const noexcept;
    void paint (juce::Graphics&) override;

private:
    struct Segment { juce::Point<float> centre; float db; int row; };
    PanelArt::Library& art;
    std::vector<Segment> segments;
    std::array<float, 4> levels { -100.0f, -100.0f, -100.0f, -100.0f };
    float greenBelowDb = -12.0f, yellowBelowDb = -3.0f;
};
