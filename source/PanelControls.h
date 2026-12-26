#pragma once

#include "PanelArt.h"
#include <juce_audio_processors/juce_audio_processors.h>

// The front panel's pieces. Each lies over the panel picture where its art was rendered,
// and shows the frame for its state (PanelArt.h).

// A knob with 129 positions. Its value is the dial position, 0 to 1 along the travel; a
// DialAttachment turns that into the parameter's value, so a printed scale (log,
// reversed or detented) reads true under the pointer.
class PanelKnob : public juce::Slider
{
public:
    // `origin` is where the parent's top left sits on the canvas its art was rendered for.
    PanelKnob (PanelArt::Library&, const juce::String& id, const juce::String& part, juce::Point<int> origin = {});

    // Stepped controls: one frame per position; the value becomes index / (count - 1).
    void setDetentFrames (std::vector<int> frames);
    int currentFrame() const;
    // Another picture of the same knob (Stereo Link's with its legend lit).
    void setPart (const juce::String& part);

    bool hitTest (int x, int y) override;
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    juce::String part;
    juce::Point<int> origin;
    float hitRadius = 40.0f;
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

// A toggle with 9 positions (frame 0 UP, 8 DOWN) and a short throw.
class PanelToggle : public juce::Button, private juce::Timer
{
public:
    PanelToggle (PanelArt::Library&, const juce::String& id, bool upWhenOn);
    ~PanelToggle() override;

    void snapToState();
    int restingFrame() const noexcept;
    int currentFrame() const noexcept { return juce::roundToInt (position); }

protected:
    void paintButton (juce::Graphics&, bool, bool) override;
    void buttonStateChanged() override;

private:
    void timerCallback() override;

    PanelArt::Library& art;
    bool upWhenOn;
    double position = 8.0, lastTickMs = 0.0;
};

// A top-bar or rail key: off, lit and hovered. Lit is set by the panel, since a key can be
// lit by its value (IN away from 0 dB) as well as by its own state.
class PanelButton : public juce::Button
{
public:
    PanelButton (PanelArt::Library&, const juce::String& id);

    void setLit (bool);
    bool isLit() const noexcept { return lit; }
    // The oversampling key's caption: which of its `count` choices it shows.
    void setChoice (int choice, int count);

protected:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    PanelArt::Library& art;
    int firstFrame = 0, framesPerState = 1;
    bool lit = false;
};

// A stretch of the panel in its lit state, shown while it applies: a meter switch's lamp
// and caption, M and S for L and R, Stereo Link's legend.
class PanelPatch : public juce::Component
{
public:
    PanelPatch (PanelArt::Library&, const juce::String& part);
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
};

// A VU meter's needle, and the meter's unlit picture while the plugin is bypassed.
class VuDisplay : public juce::Component
{
public:
    VuDisplay (PanelArt::Library&, int channel);
    // VU reading in dB, -20 to +3 on the print; lower readings rest on the stop.
    void setReading (float vu);
    float needleDegrees() const noexcept { return degrees; }
    void setLit (bool);
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    juce::String darkPart;
    std::vector<std::pair<float, float>> printScale; // (VU dB, degrees clockwise from up)
    juce::Point<float> pivot, artPivot;              // This meter's, and the needle picture's.
    float restDegrees = -57.0f, degrees = -57.0f;
    bool lit = true;
};

// The tube's glow, brightening with gain reduction.
class TubeDisplay : public juce::Component
{
public:
    TubeDisplay (PanelArt::Library&, int channel);
    void setGlow (float amount);
    float getGlow() const noexcept { return glow; }
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    juce::String part;
    float glow = 0.0f;
};

// The saturation LED: unlit, then green, orange and red as the stages are hit harder.
class SaturationLed : public juce::Component
{
public:
    SaturationLed (PanelArt::Library&, int channel);
    // 0 unlit, 1 green, 2 orange, 3 red, with crossfades between.
    void setHeat (float amount);
    float getHeat() const noexcept { return heat; }
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    juce::String part;
    float heat = 0.0f;
};

// The LED meter bay: four rows (IN L, IN R, OUT L, OUT R) of segments. One picture has
// them all lit; each row shows as much of it as its level reaches.
class LedBay : public juce::Component
{
public:
    explicit LedBay (PanelArt::Library&);
    void setLevels (std::array<float, 4> dbfs);
    int litSegments (int row) const noexcept;
    void paint (juce::Graphics&) override;

private:
    struct Row { std::vector<float> edges, db; float centreY = 0.0f; }; // Each segment's right edge and level.
    PanelArt::Library& art;
    std::array<Row, 4> rows;
    std::array<float, 4> levels { -100.0f, -100.0f, -100.0f, -100.0f };
};
