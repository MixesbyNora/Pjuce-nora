#include <BaParameters.h>
#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <WindowSize.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// The window scales as a whole (owner, 2026-12-29; docs/ui/Window-Size.md).
namespace
{
using Edition = PluginEditor::Edition;

FrontPanel& panelOf (PluginEditor& editor)
{
    for (auto* child : editor.getChildren())
        if (auto* panel = dynamic_cast<FrontPanel*> (child)) return *panel;
    throw std::runtime_error ("no front panel");
}

void forgetSize() { WindowSize::Memory::fileForTests().deleteFile(); }

// How far two pictures are apart: on average, and at the worst 8 x 8 block.
struct Difference { double mean = 0, worst = 0; juce::Point<int> at; };
Difference difference (const juce::Image& a, const juce::Image& b)
{
    REQUIRE (a.getBounds() == b.getBounds());
    Difference result;
    int blocks = 0;
    for (int y = 0; y + 8 <= a.getHeight(); y += 8)
        for (int x = 0; x + 8 <= a.getWidth(); x += 8)
        {
            auto sum = 0;
            for (int j = 0; j < 8; ++j)
                for (int i = 0; i < 8; ++i)
                {
                    const auto p = a.getPixelAt (x + i, y + j), q = b.getPixelAt (x + i, y + j);
                    sum += std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue());
                }
            const auto block = sum / 192.0;
            result.mean += block;
            if (block > result.worst)
            {
                result.worst = block;
                result.at = { x, y };
            }
            ++blocks;
        }
    result.mean /= std::max (1, blocks);
    return result;
}
}

TEST_CASE ("The window's size stays usable and on the screen", "[window-size]")
{
    CHECK (WindowSize::bounded (0.1) == Catch::Approx (WindowSize::smallest));
    CHECK (WindowSize::bounded (9.0) == Catch::Approx (WindowSize::largest));
    CHECK (WindowSize::bounded (std::numeric_limits<double>::quiet_NaN()) == Catch::Approx (1.0));
    // Both fold-outs on a 1440-pixel screen and on a small laptop's.
    const juce::Point<int> panel { 1320, 672 }, folds { 1320, 1056 };
    CHECK (WindowSize::fitting (1.0, folds, { 2560, 1415 }) == Catch::Approx (1.0));
    CHECK (WindowSize::fitting (1.0, folds, { 1440, 800 }) == Catch::Approx (710.0 / 1056.0));
    CHECK (WindowSize::fitting (0.6, folds, { 1440, 800 }) == Catch::Approx (0.6));
    CHECK (WindowSize::fitting (1.0, folds, { 1440, 300 }) == Catch::Approx (WindowSize::smallest));
    // The panel alone is wide: there the screen's width can be the limit.
    CHECK (WindowSize::fitting (1.5, panel, { 1512, 900 }) == Catch::Approx (1512.0 / 1320.0));
}

TEST_CASE ("The window scales as a whole and keeps its shape", "[window-size][editor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    forgetSize();
    PluginProcessor processor;
    PluginEditor editor (processor, Edition::product);
    auto& panel = panelOf (editor);
    CHECK (editor.getWidth() == 1320);
    CHECK (editor.getHeight() == 672);

    editor.setWindowScale (0.75);
    CHECK (editor.getWidth() == 990);
    CHECK (editor.getHeight() == 504);
    // The panel itself is laid out as ever, and its controls are where they show.
    CHECK (panel.getWidth() == 1320);
    auto* knob = panel.findKnob ("threshold");
    const auto centre = editor.getLocalPoint (knob, knob->getLocalBounds().toFloat().getCentre());
    CHECK (centre.x == Catch::Approx (250.0f * 0.75f).margin (0.01));
    CHECK (centre.y == Catch::Approx (149.0f * 0.75f).margin (0.01));
    editor.setVisible (true);
    CHECK (editor.getComponentAt (centre.roundToInt()) == knob);

    // A fold-out makes it taller at the same scale.
    panel.setPanelVisible (FrontPanel::FoldOut::visualizer, true);
    CHECK (editor.getWidth() == 990);
    CHECK (editor.getHeight() == juce::roundToInt ((672 + panel.getVisualizer().getHeight()) * 0.75));
    panel.setPanelVisible (FrontPanel::FoldOut::visualizer, false);
    CHECK (editor.getHeight() == 504);

    // Dragging the corner to a shape of another kind gives the nearest of its own.
    editor.setBoundsConstrained ({ 0, 0, 1200, 504 });
    CHECK (static_cast<double> (editor.getWidth()) / editor.getHeight() == Catch::Approx (1320.0 / 672.0).margin (0.005));
    editor.setBoundsConstrained ({ 0, 0, 100, 50 });
    CHECK (editor.getWidth() == 660);
    CHECK (editor.getWindowScale() == Catch::Approx (WindowSize::smallest).margin (0.001));

    // A host may insist on one that isn't: the panel sits in the middle, whole.
    editor.setSize (1100, 700);
    CHECK (editor.getWindowScale() == Catch::Approx (1100.0 / 1320.0));
    const auto shown = editor.getLocalArea (&panel, panel.getLocalBounds().toFloat());
    CHECK (shown.getY() == Catch::Approx (700.0f - shown.getBottom()).margin (1.1));
    CHECK (editor.getLocalBounds().toFloat().expanded (0.01f).contains (shown));
    forgetSize();
}

TEST_CASE ("The next window opens at the size last picked, whatever the session", "[window-size][state]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    forgetSize();
    PluginProcessor first, second;
    juce::MemoryBlock before, after;
    first.getStateInformation (before);
    {
        PluginEditor editor (first, Edition::product);
        editor.setSize (1056, 538); // As the corner or the host does.
    }
    first.getStateInformation (after);
    CHECK (before == after); // It is not the session's.
    {
        PluginEditor editor (second, Edition::product);
        CHECK (editor.getWidth() == 1056);
        // Making room for a fold-out isn't picking a size.
        panelOf (editor).setPanelVisible (FrontPanel::FoldOut::sidechainEq, true);
    }
    CHECK (WindowSize::Memory (second.getName()).load() == Catch::Approx (0.8));

    // Double-clicking the corner goes back to 100 %.
    {
        PluginEditor editor (first, Edition::product);
        REQUIRE (editor.resizableCorner != nullptr);
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent twice (juce::Desktop::getInstance().getMainMouseSource(), { 9.0f, 9.0f }, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
            editor.resizableCorner.get(), editor.resizableCorner.get(), now, { 9.0f, 9.0f }, now, 2, false);
        editor.mouseDoubleClick (twice);
        CHECK (editor.getWidth() == 1320);
    }
    CHECK (WindowSize::Memory (first.getName()).load() == Catch::Approx (1.0));

    // A damaged file opens at 100 %.
    REQUIRE (WindowSize::Memory::fileForTests().replaceWithText ("nonsense"));
    CHECK (PluginEditor (first, Edition::product).getWidth() == 1320);
    forgetSize();
}

TEST_CASE ("At any size the panel is the same picture, with nothing out of place", "[window-size][frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    const auto show = [&panel] (bool visualizer, bool eq)
    {
        panel.setPanelVisible (FrontPanel::FoldOut::visualizer, visualizer);
        panel.setPanelVisible (FrontPanel::FoldOut::sidechainEq, eq);
    };
    panel.findKnob ("input")->setValue (0.3, juce::sendNotificationSync);
    const auto test = [&panel] (float scale)
    {
        // The reference is the 2x picture, scaled in one piece.
        const auto full = panel.createComponentSnapshot (panel.getLocalBounds(), true, 2.0f);
        const auto shown = panel.createComponentSnapshot (panel.getLocalBounds(), true, scale);
        juce::Image reference (juce::Image::ARGB, shown.getWidth(), shown.getHeight(), true);
        {
            juce::Graphics g (reference);
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.drawImageTransformed (full, juce::AffineTransform::scale (scale * 0.5f));
        }
        const auto apart = difference (shown, reference);
        CAPTURE (scale, panel.getHeight(), apart.mean, apart.worst, juce::roundToInt (static_cast<float> (apart.at.x) / scale), juce::roundToInt (static_cast<float> (apart.at.y) / scale));
        // One pixel off, it would be 2.7 or more on average and 40 at worst.
        CHECK (apart.mean < 1.3);
        CHECK (apart.worst < 30.0);

        // Redrawing part of it, as the meters do, gives the same as all of it.
        const auto w = shown.getWidth(), h = shown.getHeight();
        for (const auto& part : { juce::Rectangle<int> (w / 9, h / 7, w / 3, h / 2), juce::Rectangle<int> (w / 2 + 3, h / 11, w / 5 + 1, h * 4 / 5) })
        {
            juce::Image again (juce::Image::ARGB, w, h, true);
            {
                juce::Graphics g (again);
                g.reduceClipRegion (part);
                g.addTransform (juce::AffineTransform::scale (static_cast<float> (w) / static_cast<float> (panel.getWidth()), static_cast<float> (h) / static_cast<float> (panel.getHeight())));
                panel.paintEntireComponent (g, false);
            }
            CHECK (difference (again.getClippedImage (part), shown.getClippedImage (part)).worst < 1.0);
        }
    };
    SECTION ("Front panel")
    {
        for (const auto scale : { 0.5f, 0.625f, 1.125f, 1.375f }) test (scale);
    }
    SECTION ("Both fold-outs")
    {
        show (true, true);
        for (const auto scale : { 0.625f, 1.125f }) test (scale);
    }
    SECTION ("The EQ alone, higher than it was rendered")
    {
        show (false, true);
        for (const auto scale : { 0.75f, 1.25f }) test (scale);
    }
}

TEST_CASE ("Redrawing a scaled panel costs about what it does at 100 %", "[window-size][frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    const auto fastest = [&panel] (float scale)
    {
        (void) panel.createComponentSnapshot (panel.getLocalBounds(), true, scale); // Prepares the art.
        auto best = 1.0e9;
        for (int i = 0; i < 8; ++i)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            (void) panel.createComponentSnapshot (panel.getLocalBounds(), true, scale);
            best = std::min (best, juce::Time::getMillisecondCounterHiRes() - start);
        }
        return best;
    };
    const auto normal = fastest (1.0f), scaled = fastest (1.25f);
    CAPTURE (normal, scaled);
    CHECK (scaled < 5.0 * normal + 2.0); // Scaling the art at every paint took 25 times as long.
}

TEST_CASE ("Shown smaller to fit the screen, the window forgets nothing", "[window-size][editor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    forgetSize();
    PluginProcessor processor;
    {
        PluginEditor editor (processor, Edition::dev);
        editor.setWindowScale (WindowSize::largest);
        const auto picked = editor.getWidth();
        const auto show = [&editor] (bool on)
        {
            for (const auto fold : { FrontPanel::FoldOut::visualizer, FrontPanel::FoldOut::sidechainEq }) panelOf (editor).setPanelVisible (fold, on);
        };
        show (true); // On most screens this makes it smaller.
        for (const auto* id : { "voicingToggle", "voicingStageTube", "voicingStageInput", "voicingToggle", "allParametersToggle", "allParametersToggle" })
        {
            auto* button = dynamic_cast<juce::Button*> (editor.findChildWithID (id));
            REQUIRE (button != nullptr);
            button->onClick();
        }
        show (false);
        CHECK (editor.getWidth() == picked);
    }
    CHECK (WindowSize::Memory (processor.getName()).load() == Catch::Approx (WindowSize::largest));
    forgetSize();
}

TEST_CASE ("Two windows of different sizes keep their art, and a drag leaves none behind", "[window-size][frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    juce::SharedResourcePointer<PanelArt::Library> art;
    const auto before = art->picturesHeld();
    const auto paint = [] (FrontPanel& panel, float scale) { (void) panel.createComponentSnapshot (panel.getLocalBounds(), true, scale); };
    {
        FrontPanel plain (processor), folded (processor);
        for (const auto fold : { FrontPanel::FoldOut::visualizer, FrontPanel::FoldOut::sidechainEq }) folded.setPanelVisible (fold, true);

        // As on a high-density screen at 150 %, the taller one shown smaller to fit.
        for (int i = 0; i < 2; ++i)
        {
            paint (plain, 3.0f);
            paint (folded, 2.5f);
        }
        const auto decoded = art->framesDecoded();
        for (int i = 0; i < 3; ++i)
        {
            paint (plain, 3.0f);
            paint (folded, 2.5f);
        }
        CHECK (art->framesDecoded() == decoded);
        CHECK (art->picturesHeld() == before + 4);

        // Dragging the corner through many sizes: only the last is kept, and nothing is
        // decoded for them again.
        paint (plain, 1.11f);
        const auto dragging = art->framesDecoded();
        for (int i = 0; i < 12; ++i) paint (plain, 1.12f + 0.01f * static_cast<float> (i));
        CHECK (art->framesDecoded() == dragging);
        CHECK (art->picturesHeld() == before + 4);
        CHECK (art->cachedBytes() <= PanelArt::Library::cacheLimitBytes);
        paint (plain, 1.0f);
        CHECK (art->picturesHeld() == before + 3);
    }
    CHECK (art->picturesHeld() == before);
}
