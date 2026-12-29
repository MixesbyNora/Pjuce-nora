#include <FrontPanel.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace
{
constexpr auto quiet = -100.0f;
const juce::String silence (juce::CharPointer_UTF8 ("-\xe2\x88\x9e"));

struct Meters
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::SharedResourcePointer<PanelArt::Library> art;
    TallMeters meters { *art };
    double now = 1000.0;

    void show (std::array<float, 4> levels, std::array<float, 2> reduction = {}, bool midSide = false, double laterMs = 33.0)
    {
        now += laterMs;
        meters.update (levels, levels, reduction, midSide, now);
    }
    void click (juce::Point<int> at, int modifiers = juce::ModifierKeys::leftButtonModifier)
    {
        const auto time = juce::Time::getCurrentTime();
        const juce::MouseEvent e { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys (modifiers), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
            &meters, &meters, time, at.toFloat(), time, 1, false };
        static_cast<juce::Component&> (meters).mouseUp (e);
    }
    juce::Image picture() { return meters.createComponentSnapshot (meters.getLocalBounds(), true, 1.0f); }
};

juce::Colour at (const juce::Image& picture, float canvasX, float canvasY) { return picture.getPixelAt (juce::roundToInt (canvasX), juce::roundToInt (canvasY) - 602); }
bool differ (juce::Colour a, juce::Colour b) { return std::abs (a.getPerceivedBrightness() - b.getPerceivedBrightness()) > 0.15f; }

// Whether anything in this stretch of the canvas looks different.
bool changed (const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area)
{
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (differ (at (a, static_cast<float> (x), static_cast<float> (y)), at (b, static_cast<float> (x), static_cast<float> (y)))) return true;
    return false;
}
}

TEST_CASE ("The taller meter strip's bars and numbers follow the levels", "[meters]")
{
    Meters m;
    auto& meters = m.meters;
    for (int r = 0; r < TallMeters::rowCount; ++r)
    {
        CHECK (meters.litSegments (r) == 0);
        CHECK (meters.readout (r) == (r < TallMeters::levelRows ? silence : juce::String ("0.0")));
    }
    // 72 segments for 60 dB.
    m.show ({ 0.0f, -30.0f, -6.04f, -59.0f });
    CHECK (meters.litSegments (0) == 72);
    CHECK (meters.litSegments (1) == 36);
    CHECK (meters.litSegments (3) == 1);
    CHECK (meters.readout (0) == "0.0");
    CHECK (meters.readout (1) == "-30.0");
    CHECK (meters.readout (2) == "-6.0");
    CHECK_FALSE (meters.isOver (0));

    // The bars fall; the numbers keep the highest peak until they are clicked.
    m.show ({ quiet, quiet, -12.0f, quiet });
    CHECK (meters.litSegments (0) == 0);
    CHECK (meters.readout (0) == "0.0");
    CHECK (meters.readout (2) == "-6.0");
    m.show ({ 1.26f, quiet, quiet, quiet });
    CHECK (meters.litSegments (0) == 72);
    CHECK (meters.readout (0) == "+1.3");
    CHECK (meters.isOver (0));

    m.click (meters.readoutArea (1).getCentre(), juce::ModifierKeys::rightButtonModifier);
    CHECK (meters.readout (0) == "+1.3");
    m.click ({ 400, 60 });
    CHECK (meters.readout (0) == "+1.3");
    m.click (meters.readoutArea (1).getCentre());
    for (int r = 0; r < TallMeters::levelRows; ++r) CHECK (meters.readout (r) == silence);
    CHECK_FALSE (meters.isOver (0));
    m.show ({ -20.0f, quiet, quiet, quiet });
    CHECK (meters.readout (0) == "-20.0");
}

TEST_CASE ("The taller meter strip shows each channel's gain reduction", "[meters]")
{
    Meters m;
    auto& meters = m.meters;
    // 3 segments per dB, 24 dB in all; the number goes on.
    m.show ({ quiet, quiet, quiet, quiet }, { 6.0f, 30.0f });
    CHECK (meters.litSegments (4) == 18);
    CHECK (meters.litSegments (5) == 72);
    CHECK (meters.readout (4) == "-6.0");
    CHECK (meters.readout (5) == "-30.0");
    // The bar follows at once; the number holds long enough to read, then follows.
    m.show ({ quiet, quiet, quiet, quiet }, { 2.0f, 0.0f });
    CHECK (meters.litSegments (4) == 6);
    CHECK (meters.readout (4) == "-6.0");
    m.show ({ quiet, quiet, quiet, quiet }, { 7.0f, 0.0f }); // Deeper shows straight away.
    CHECK (meters.readout (4) == "-7.0");
    m.show ({ quiet, quiet, quiet, quiet }, { 0.02f, 0.0f }, false, 500.0);
    CHECK (meters.readout (4) == "0.0");
    CHECK (meters.readout (5) == "0.0");
    CHECK (meters.litSegments (5) == 0);
}

TEST_CASE ("The taller meter strip draws levels from the left and reduction from the right", "[meters]")
{
    Meters m;
    const auto dark = m.picture();
    m.show ({ -30.0f, quiet, quiet, quiet }, { 0.0f, 12.0f });
    const auto lit = m.picture();
    // The bars run from x 160 to 1168; -30 dB and 12 dB are both the middle.
    CHECK (differ (at (lit, 167.0f, 635.0f), at (dark, 167.0f, 635.0f)));
    CHECK (differ (at (lit, 657.0f, 635.0f), at (dark, 657.0f, 635.0f)));
    CHECK_FALSE (differ (at (lit, 671.0f, 635.0f), at (dark, 671.0f, 635.0f)));
    CHECK_FALSE (differ (at (lit, 167.0f, 649.0f), at (dark, 167.0f, 649.0f)));
    CHECK (differ (at (lit, 1161.0f, 730.0f), at (dark, 1161.0f, 730.0f)));
    CHECK (differ (at (lit, 671.0f, 730.0f), at (dark, 671.0f, 730.0f)));
    CHECK_FALSE (differ (at (lit, 657.0f, 730.0f), at (dark, 657.0f, 730.0f)));
    CHECK_FALSE (differ (at (lit, 1161.0f, 716.0f), at (dark, 1161.0f, 716.0f)));
    // The numbers beside them, and only GR's names change in the M/S modes.
    CHECK (changed (dark, lit, { 1190, 628, 64, 14 }));
    CHECK (changed (dark, lit, { 1190, 723, 64, 14 }));
    CHECK_FALSE (changed (dark, lit, { 1190, 709, 64, 14 }));
    m.show ({ -30.0f, quiet, quiet, quiet }, { 0.0f, 12.0f }, true);
    const auto midSide = m.picture();
    CHECK (changed (lit, midSide, { 110, 709, 33, 14 }));
    CHECK (changed (lit, midSide, { 110, 723, 33, 14 }));
    CHECK_FALSE (changed (lit, midSide, { 100, 628, 43, 60 }));
}

TEST_CASE ("The meter strip's key opens it and the session remembers", "[meters]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    panel.setVisible (true); // For getComponentAt().
    auto* key = panel.findButton ("meterBay");
    REQUIRE (key != nullptr);
    CHECK_FALSE (key->isLit());
    CHECK (panel.ledBay().isVisible());
    CHECK_FALSE (panel.getTallMeters().isVisible());
    CHECK (panel.getHeight() == 672);
    // Between the strip's edge and its names.
    CHECK (juce::Rectangle<int> (43, 607, 65, 57).contains (key->getBounds()));

    key->onClick();
    CHECK (key->isLit());
    CHECK_FALSE (panel.ledBay().isVisible());
    CHECK (panel.getTallMeters().isVisible());
    CHECK (panel.getHeight() == 752);
    CHECK (panel.getTallMeters().getBottom() == 752);
    CHECK (panel.getComponentAt (key->getBounds().getCentre()) == key); // On top of it, to close it again.

    // The panels that fold out move down, and the parts picker leaves it as it is.
    panel.setPanelVisible (FrontPanel::FoldOut::sidechainEq, true);
    CHECK (panel.getSidechainEq().getY() == 752);
    panel.setPanelVisible (FrontPanel::FoldOut::visualizer, true);
    CHECK (panel.getVisualizer().getY() == 752);
    CHECK (panel.getHeight() == 752 + 164 + 220);
    panel.setInsideVisible (true);
    CHECK (panel.getTallMeters().isVisible());
    CHECK (panel.getInside().getBottom() <= panel.getTallMeters().getY());

    juce::MemoryBlock block;
    processor.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    FrontPanel again (restored);
    CHECK (again.areMetersTall());
    again.findButton ("meterBay")->onClick();
    CHECK (again.ledBay().isVisible());
    CHECK (again.getHeight() == 672 + 164 + 220);
}

namespace
{
// The plugin with its panel open and the taller strip shown, compressing the left channel.
struct Playing
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    std::unique_ptr<FrontPanel> panel;
    int position = 0;

    Playing()
    {
        set (CompressorParameters::channelModeId, 1.0f); // L/R Unlinked.
        set ("threshold", -30.0f);
        processor.prepareToPlay (48000.0, 512);
    }
    void set (const juce::String& id, float value)
    {
        auto& p = processor.getRangedParameter (id);
        p.setValueNotifyingHost (p.convertTo0to1 (value));
    }
    void open()
    {
        panel = std::make_unique<FrontPanel> (processor);
        panel->setMetersTall (true);
    }
    void play (float left, float right, int blocks)
    {
        juce::MidiBuffer midi;
        for (int block = 0; block < blocks; ++block)
        {
            juce::AudioBuffer<float> b (2, 512);
            for (int n = 0; n < 512; ++n, ++position)
            {
                const auto sine = static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * position / 48000.0));
                b.setSample (0, n, left * sine);
                b.setSample (1, n, right * sine);
            }
            processor.processBlock (b, midi);
        }
    }
    float number (int row) const { return panel->getTallMeters().readout (row).getFloatValue(); }
};
}

TEST_CASE ("The taller meter strip reads the plugin's own levels and gain reduction", "[meters]")
{
    Playing p;
    p.open();
    p.play (0.5f, 0.001f, 94);
    p.panel->updateDisplays();
    auto& meters = p.panel->getTallMeters();
    CHECK (p.number (0) == Catch::Approx (-6.0f).margin (0.11f));
    CHECK (p.number (1) == Catch::Approx (-60.0f).margin (0.11f));
    CHECK (p.number (2) < 0.0f);
    CHECK (p.number (4) == Catch::Approx (-p.processor.getGainReductionDb (0)).margin (0.06f));
    CHECK (p.number (4) < -1.0f);
    CHECK (p.number (5) == Catch::Approx (-p.processor.getGainReductionDb (1)).margin (0.06f));
    CHECK (meters.litSegments (4) > meters.litSegments (5));

    // Bypassed, the bars go dark and the peaks stay.
    p.set (BaParameters::bypass.id, 1.0f);
    for (int i = 0; i < 3; ++i) p.panel->updateDisplays();
    for (int r = 0; r < TallMeters::rowCount; ++r) CHECK (meters.litSegments (r) == 0);
    CHECK (p.number (0) == Catch::Approx (-6.0f).margin (0.11f));
}

TEST_CASE ("The peak numbers leave out what played before the window opened", "[meters]")
{
    Playing p;
    p.play (0.9f, 0.9f, 20);
    p.open();
    for (int r = 0; r < TallMeters::levelRows; ++r) CHECK (p.panel->getTallMeters().readout (r) == silence);
    p.play (0.1f, 0.1f, 20);
    p.panel->updateDisplays();
    CHECK (p.number (0) == Catch::Approx (-20.0f).margin (0.11f));
}

TEST_CASE ("The peak numbers leave out bypassed sound, also right after bypass", "[meters]")
{
    Playing p;
    p.open();
    p.play (0.9f, 0.9f, 94); // Settled, so that the attack's peak is gone:
    p.panel->updateDisplays();
    p.panel->getTallMeters().resetPeaks();
    p.play (0.9f, 0.9f, 20);
    p.panel->updateDisplays();
    const auto compressed = p.number (2);
    REQUIRE (compressed < -3.0f); // The dry peak is -0.9.

    p.set (BaParameters::bypass.id, 1.0f);
    p.play (0.9f, 0.9f, 20);
    p.panel->updateDisplays();
    p.play (0.9f, 0.9f, 20); // Still bypassed when it is switched off:
    p.set (BaParameters::bypass.id, 0.0f);
    p.panel->updateDisplays();
    p.play (0.9f, 0.9f, 20); // and the fade's rest.
    p.panel->updateDisplays();
    CHECK (p.number (2) == Catch::Approx (compressed).margin (0.15f));

    // Later, new peaks count again.
    juce::Thread::sleep (300);
    p.panel->updateDisplays();
    p.play (1.0f, 1.0f, 20);
    p.panel->updateDisplays();
    CHECK (p.number (0) == Catch::Approx (0.0f).margin (0.11f));
}

TEST_CASE ("The panel shows the deepest gain reduction since it last looked", "[meters]")
{
    Playing p;
    p.open();
    p.play (0.001f, 0.001f, 40);
    p.panel->updateDisplays();
    // A burst that is over before the panel looks again.
    auto deepest = 0.0f;
    for (int i = 0; i < 120; ++i)
    {
        p.play (i < 8 ? 0.9f : 0.0f, 0.0f, 1);
        deepest = std::max (deepest, p.processor.getGainReductionDb (0));
    }
    REQUIRE (deepest > 8.0f);
    REQUIRE (p.processor.getGainReductionDb (0) < 0.5f * deepest); // The latest block's alone says little.
    p.panel->updateDisplays();
    CHECK (p.number (4) == Catch::Approx (-deepest).margin (0.06f));
    CHECK (p.panel->getTallMeters().litSegments (4) == juce::roundToInt (deepest * 3.0f));
    // The needle arrives too: its angle is the print's for that reading.
    auto lowest = 90.0f;
    for (int i = 0; i < 5; ++i)
    {
        juce::Thread::sleep (30);
        p.panel->updateDisplays();
        lowest = std::min (lowest, p.panel->vu (0).needleDegrees());
    }
    juce::SharedResourcePointer<PanelArt::Library> art;
    VuDisplay reference (*art, 0);
    reference.setReading (-deepest);
    CHECK (lowest == Catch::Approx (reference.needleDegrees()).margin (1.0f));
    // The right channel had nothing to reduce.
    CHECK (p.panel->vu (1).needleDegrees() == Catch::Approx (35.0f).margin (0.5f));
}

TEST_CASE ("The VU needle doesn't dip when no new block has come yet", "[meters]")
{
    Playing p;
    p.processor.setPanelSetting ("meterSource1", 1); // IN.
    p.open();
    p.play (0.1995f, 0.1995f, 40); // -14 dBFS, 0 VU with 18 dB of headroom.
    for (int i = 0; i < 10; ++i)
    {
        p.play (0.1995f, 0.1995f, 4);
        p.panel->updateDisplays();
        juce::Thread::sleep (30);
    }
    const auto& meter = p.panel->vu (0);
    REQUIRE (meter.needleDegrees() == Catch::Approx (35.0f).margin (1.0f));
    const auto bars = p.panel->ledBay().litSegments (0);
    p.panel->updateDisplays(); // Nothing new since the last look.
    CHECK (meter.needleDegrees() == Catch::Approx (35.0f).margin (1.0f));
    CHECK (p.panel->ledBay().litSegments (0) == bars);

    // Silence is news, and so is audio that has stopped.
    p.play (0.0f, 0.0f, 1);
    p.panel->updateDisplays();
    juce::Thread::sleep (200);
    p.play (0.0f, 0.0f, 1);
    p.panel->updateDisplays();
    CHECK (meter.needleDegrees() < -20.0f);
    p.play (0.1995f, 0.1995f, 4);
    p.panel->updateDisplays();
    juce::Thread::sleep (400);
    p.panel->updateDisplays();
    CHECK (meter.needleDegrees() < -20.0f);
}

TEST_CASE ("The VU needle points at every number on its dial", "[meters]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::SharedResourcePointer<PanelArt::Library> art;
    const auto& print = art->layout()["vu_print_metadata"];
    VuDisplay meter (*art, 0);
    REQUIRE (print["values"].size() == 11);
    for (int i = 0; i < print["values"].size(); ++i)
    {
        const auto value = static_cast<float> (static_cast<double> (print["values"][i]));
        CAPTURE (value);
        VuNeedle needle;
        meter.setReading (needle.update (value, value <= 0.0f, 10.0));
        CHECK (meter.needleDegrees() == Catch::Approx (static_cast<double> (print["angles"][i])).margin (0.1));
    }
}
