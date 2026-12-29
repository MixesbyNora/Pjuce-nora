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
    // How far from its centre the mouse takes hold of it, when the layout doesn't say.
    void setHitRadius (float radius) noexcept { hitRadius = radius; }

    bool hitTest (int x, int y) override;
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    juce::String part;
    juce::Point<int> origin;
    float hitRadius = 40.0f;
    std::vector<int> detentFrames;
};

// A small plate above a control that has no printed scale, with its value while it is moved.
class ValueTag : public juce::Component
{
public:
    explicit ValueTag (PanelArt::Library&);
    // Over that knob, from now until a moment after it is let go. The spec is the layout's,
    // for that knob: its plate, how far above and the size of the number.
    void show (PanelKnob&, juce::RangedAudioParameter&, const juce::var& spec);
    // Follows the value and hides when it is time; the panel's timer calls it.
    void update (double nowMs);
    const PanelKnob* shownFor() const noexcept { return isVisible() ? knob : nullptr; }
    const juce::String& getText() const noexcept { return text; }
    void paint (juce::Graphics&) override;

    static constexpr double lingerMs = 1000.0;

private:
    PanelArt::Library& art;
    PanelKnob* knob = nullptr;
    juce::RangedAudioParameter* parameter = nullptr;
    juce::String plate, text;
    float textSize = 12.0f;
    double movedMs = 0.0;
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
    bool updating = false, inGesture = false;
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
    // `origin` is where the parent's top left sits on the canvas its art was rendered for.
    PanelButton (PanelArt::Library&, const juce::String& id, juce::Point<int> origin = {});

    void setLit (bool);
    bool isLit() const noexcept { return lit; }
    // A dropdown's caption: which of its `count` choices it shows.
    void setChoice (int choice, int count);
    // A band key's lamp, on or off.
    void setLamp (bool);
    // Out of use: dimmed and not clickable. Its picture is the one after all the others.
    void setInactive (bool);

protected:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    PanelArt::Library& art;
    juce::Point<int> origin;
    int firstFrame = 0, framesPerState = 1;
    bool lit = false;
};

// A stretch of the panel in its lit state, shown while it applies: a meter switch's lamp
// and caption, M and S for L and R, Stereo Link's legend.
class PanelPatch : public juce::Component
{
public:
    PanelPatch (PanelArt::Library&, const juce::String& part, juce::Point<int> origin = {});
    void paint (juce::Graphics&) override;

private:
    PanelArt::Library& art;
    juce::Point<int> origin;
};

// A dropdown's list: a blank plate with rows, one of them the choice in use or each with
// its own lamp.
class PanelMenu : public juce::Component
{
public:
    struct Spec
    {
        juce::String plate, header;
        juce::Point<int> position; // On the parent.
        juce::StringArray rows, lamps; // Each row's lit lamp, if it has one.
        std::vector<int> headings;     // Rows that only name the section below them.
        float rowTop = 27.0f, rowPitch = 27.0f, rowsLeft = -1.0f; // Centred unless a left edge is given.
    };
    PanelMenu (PanelArt::Library&, const juce::String& id, Spec, std::function<void (int)> onChoose);

    void setSelected (int row);
    void setLamp (int row, bool);
    juce::Point<float> rowCentre (int row) const;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { setHovered (rowAt (e.position.y)); }
    void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }
    void mouseUp (const juce::MouseEvent&) override;

private:
    int rowAt (float y) const; // -1 for none, or a heading.
    bool isHeading (int row) const;
    void setHovered (int row);

    PanelArt::Library& art;
    Spec spec;
    std::function<void (int)> choose;
    std::vector<bool> lit;
    int hovered = -1, selected = -1;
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
