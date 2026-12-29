#pragma once

#include "PanelControls.h"

// The parts picker: the unit seen from above with its lid off, in place of the front
// panel's controls (docs/ui/Inside-View.md). The top bar and the level meters stay.
// It only shows what is fitted; a click on a part opens a card that says what it is.
// Nothing here changes the sound, and there are no other models to choose yet.
class InsidePanel : public juce::Component
{
public:
    explicit InsidePanel (PanelArt::Library&);
    ~InsidePanel() override;

    struct State
    {
        std::array<float, 2> glow {}; // Each channel's gain tube, 0 at rest to 1.
        bool midSide = false, outputTubeOut = false, outputTransformerOut = false;
        int unitNumber = 1;
    };
    void update (const State&);

    // The card beside a part; positions are named as in the layout ("gainTube1").
    void openCard (const juce::String& position);
    void closeCard();
    const juce::String& openPosition() const noexcept { return selected; }
    const juce::String& hoveredPosition() const noexcept { return hovered; }
    juce::Component& getCard() const;
    // The part at a place on this component, or nothing.
    juce::String positionAt (juce::Point<float>) const;
    juce::Rectangle<int> areaOf (const juce::String& position) const;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    class Layer;
    class Card;
    class Serial;
    struct Position
    {
        juce::String id, part;
        juce::Rectangle<int> area; // On this component.
        Layer* line = nullptr;
    };
    const Position* find (const juce::String& id) const;
    void setHovered (const juce::String& id);
    void showLines();

    PanelArt::Library& art;
    std::shared_ptr<const PanelArt::Library::Picture> background; // At this window's size.
    juce::OwnedArray<Layer> layers;
    Layer* taken = nullptr; // The chassis without the output tube, its transformer, or both.
    std::array<Layer*, 2> glows {}, midSideNames {};
    std::unique_ptr<Serial> serial;
    std::vector<Position> positions;
    std::unique_ptr<Card> card;
    juce::String hovered, selected, pressed;
    State shown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InsidePanel)
};
