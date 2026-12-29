#pragma once

#include "PanelArt.h"

// The meter strip opened with its + key: bigger bars for the input and output, each with its
// highest peak in numbers, and for both channels' gain reduction. It covers the plain strip
// and makes the front panel taller by extraHeight(). Its layout is "tall_meters".
class TallMeters : public juce::Component
{
public:
    explicit TallMeters (PanelArt::Library&);

    int extraHeight() const noexcept { return extra; }
    // `peaksDb` are the highest since the last update, `barsDb` what the bars show; in, in,
    // out, out. The numbers go on reading while it is hidden, so they are right when it opens.
    void update (const std::array<float, 4>& barsDb, const std::array<float, 4>& peaksDb, std::array<float, 2> reductionDb, bool midSide, double nowMs);
    // A click on the numbers starts the peaks anew.
    void resetPeaks();

    // Rows 0 to 3 are the levels, 4 and 5 the gain reduction.
    static constexpr int levelRows = 4, rowCount = 6;
    int litSegments (int row) const noexcept { return rows[static_cast<std::size_t> (row)].lit; }
    juce::String readout (int row) const { return rows[static_cast<std::size_t> (row)].text; }
    bool isOver (int row) const noexcept { return rows[static_cast<std::size_t> (row)].over; }
    juce::Rectangle<int> readoutArea (int row) const;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool hitTest (int x, int y) override;

private:
    struct Row
    {
        float centreY = 0.0f; // On the canvas.
        int lit = 0;
        juce::String text;
        bool over = false; // Past full scale: its number turns red.
    };
    juce::Rectangle<int> barArea (int row, int firstSegment, int lastSegment) const;
    void show (int row, int lit, const juce::String& text, bool over);
    void writePeaks();

    PanelArt::Library& art;
    std::shared_ptr<const PanelArt::Library::Picture> picture; // At this window's size.
    juce::Point<int> origin;
    int extra = 0, segments = 0;
    float barsLeft = 0.0f, pitch = 0.0f, levelRange = 60.0f, reductionRange = 24.0f;
    float numbersRight = 0.0f, numberSize = 0.0f;
    juce::Point<int> numberArea;
    juce::Rectangle<int> midSideArea;
    std::array<Row, rowCount> rows;
    std::array<float, levelRows> highest;
    std::array<float, 2> shownReduction {};
    std::array<double, 2> reductionUntilMs {};
    bool midSideNames = false;
};
