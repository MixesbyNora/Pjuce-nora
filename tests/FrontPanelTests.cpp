#include "helpers/test_helpers.h"
#include <BinaryData.h>
#include <BaParameters.h>
#include <CompressorParameters.h>
#include <FrontPanel.h>
#include <PanelArt.h>
#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace
{
juce::RangedAudioParameter* parameter (PluginProcessor& processor, const juce::String& id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
            return ranged;
    return nullptr;
}

void set (PluginProcessor& processor, const juce::String& id, float value)
{
    auto* p = parameter (processor, id);
    REQUIRE (p != nullptr);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

float get (PluginProcessor& processor, const juce::String& id)
{
    auto* p = parameter (processor, id);
    REQUIRE (p != nullptr);
    return p->convertFrom0to1 (p->getValue());
}

// Clicks are posted messages: wait until this one has been handled, however busy the
// machine is, then briefly for anything it posts itself.
void click (juce::Button& button)
{
    button.triggerClick();
    auto handled = std::make_shared<bool> (false);
    juce::MessageManager::callAsync ([handled] { *handled = true; });
    for (int i = 0; i < 1000 && ! *handled; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
    REQUIRE (*handled);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
}

FrontPanel* findPanel (juce::Component& editor)
{
    for (auto* child : editor.getChildren())
        if (auto* panel = dynamic_cast<FrontPanel*> (child))
            return panel;
    return nullptr;
}
}

TEST_CASE ("The panel art loads, with every position of every control", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::SharedResourcePointer<PanelArt::Library> art;
    CHECK (art->canvas() == juce::Point<int> (1320, 672));
    auto whole = art->canvas();
    const auto check = [&] (const juce::String& id, std::size_t frames)
    {
        CAPTURE (id);
        const auto* part = art->part (id);
        REQUIRE (part != nullptr);
        CHECK (part->frames.size() == frames);
        CHECK (juce::Rectangle<int> (whole.x, whole.y).contains (part->bounds));
        for (const auto density : { 1, 2 })
        {
            const auto image = art->image (*part, part->frames.back().number, density);
            CHECK (image.getWidth() == part->bounds.getWidth() * density);
            CHECK (image.getHeight() == part->bounds.getHeight() * density);
        }
    };
    check ("base", 1);
    for (const auto* id : { "plate_panelsMenu", "lit_panelsVisualizer", "lit_panelsSidechainEq" })
        check (id, 1);
    check ("key_panels", 3);
    // The fold-out panels' art lies below the unit, both open.
    whole.y = 1056;
    for (const auto* id : { "fold_visualizer", "fold_sidechainEq", "plate_eqMenu", "eqFreqOff", "eqGainOff", "eqQOff", "dim_eqFreq", "dim_eqGain", "dim_eqQ" })
        check (id, 1);
    for (const auto* id : { "eqFreq", "eqGain", "eqQ" }) check (id, 129);
    for (const auto* id : { "visualizerChannel0", "visualizerChannel1", "visualizerChannel2", "eqChannel1", "eqLink", "eqChannel2" })
        check (juce::String ("key_") + id, 3);
    for (const auto* id : { "Hp", "1", "2", "3", "4", "5", "6", "Lp" }) check (juce::String ("key_eqBand") + id, 7);
    for (const auto* id : { "Low", "Peak", "High" }) check (juce::String ("key_eqShape") + id, 4);
    check ("key_eqMode", 24);
    whole = art->canvas();
    for (const auto* id : { "input", "threshold", "fbff", "makeup", "attack", "release", "calibration", "dcThreshold" })
        for (const auto* channel : { "", "2" })
            check (juce::String (id) + channel, 129);
    for (const auto* id : { "stereoLink", "stereoLinkLit", "releaseMod", "air", "compMix", "tubeDrive", "xfrmDrive", "plate_knob" })
        check (id, 129);
    check ("scFilter", 8);
    check ("scFilter2", 8);
    check ("channelMode", 6);
    for (const auto* id : { "meterGr1", "meterIn1", "meterOut1", "meterOff1", "meterGr2", "meterIn2", "meterOut2", "meterOff2", "xfrmOut", "outputTubeOut" })
        check (id, 9);
    for (const auto* id : { "lfm", "headroom", "inGain", "outGain", "mix", "ioLink", "bypass", "controlLink", "meterBay", "monitor0", "monitor1", "monitor2", "monitor3" })
        check (juce::String ("key_") + id, 3);
    check ("key_oversampling", 18);
    for (const auto* channel : { "1", "2" })
    {
        check (juce::String ("tube") + channel, 5);
        check (juce::String ("led") + channel, 3);
        check (juce::String ("vu") + channel + "Dark", 1);
        check (juce::String ("lit_channelName") + channel, 1);
        for (const auto* source : { "Gr", "In", "Out" })
            check (juce::String ("lit_meter") + source + channel, 1);
    }
    whole.y = 752; // With the meter strip opened.
    for (const auto* id : { "tallMeters", "tallBars", "lit_tallMidSide" }) check (id, 1);
    whole = art->canvas();
    for (const auto* id : { "bars", "lit_stereoLink", "plate_menu", "plate_popover", "plate_valueTag", "plate_valueTagNarrow" })
        check (id, 1);
    REQUIRE (art->part ("needle") != nullptr);
    CHECK (art->part ("needle")->frames.size() == 1);
    CHECK (PanelArt::Library::frameForDegrees (-135.0f) == 0);
    CHECK (PanelArt::Library::frameForDegrees (0.0f) == 64);
    CHECK (PanelArt::Library::frameForDegrees (135.0f) == 128);
}

TEST_CASE ("The panel keeps recent art between paints, within its memory limit", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::SharedResourcePointer<PanelArt::Library> art;
    const auto& base = *art->part ("base");
    const auto first = art->image (base, 0, 1);
    CHECK (art->image (base, 0, 1).getPixelData() == first.getPixelData());
    for (const auto* id : { "input", "threshold", "fbff", "makeup", "input2", "threshold2" })
        for (int frame = 0; frame < 129; ++frame)
            (void) art->image (*art->part (id), frame, 2);
    CHECK (art->cachedBytes() <= PanelArt::Library::cacheLimitBytes);
    CHECK (art->image (base, 0, 1).getPixelData() == first.getPixelData());

    // Everything one paint shows, with both panels open and on a 1x and a 2x screen, is
    // still there for the next: nothing is decoded twice.
    struct Shown { const PanelArt::Part* part; int density; juce::Image image; };
    std::vector<Shown> all;
    for (const auto density : { 1, 2 })
        for (const auto* id : { "base", "fold_visualizer", "fold_sidechainEq", "input", "input2", "threshold", "threshold2", "attack", "attack2", "release",
                 "release2", "scFilter", "scFilter2", "fbff", "fbff2", "makeup", "makeup2", "channelMode", "stereoLink", "dcThreshold", "dcThreshold2", "calibration", "calibration2", "plate_valueTag", "plate_valueTagNarrow", "releaseMod", "air",
                 "compMix", "tubeDrive", "xfrmDrive", "tube1", "tube2", "vu1Dark", "vu2Dark", "bars", "eqFreq", "eqGain", "eqQ", "key_oversampling", "key_panels" })
            all.push_back ({ art->part (id), density, art->image (*art->part (id), 0, density) });
    for (const auto& one : all)
        CHECK (art->image (*one.part, 0, one.density).getPixelData() == one.image.getPixelData());
}

TEST_CASE ("Each control lies over its own place in the panel picture without a seam", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::SharedResourcePointer<PanelArt::Library> art;
    // Where the panel's picture has a control, the control's own picture matches it. That is
    // its default, except for Threshold and the two drives: -18 dB and 50 % when the panel
    // was rendered.
    const auto base = art->image (*art->part ("base"), 0, 2).convertedToFormat (juce::Image::ARGB);
    const std::vector<std::pair<const char*, int>> defaults { { "input", 64 }, { "threshold2", 58 }, { "attack", 85 }, { "makeup", 0 }, { "calibration", 64 }, { "dcThreshold", 64 }, { "dcThreshold2", 64 },
        { "channelMode", 0 }, { "stereoLink", 128 }, { "releaseMod", 64 }, { "air", 0 }, { "compMix", 128 }, { "tubeDrive", 64 }, { "xfrmDrive", 64 }, { "key_monitor1", 0 }, { "key_bypass", 0 },
        { "tube1", 0 }, { "tube2", 0 }, { "meterGr1", 8 }, { "meterIn1", 8 }, { "meterOut1", 8 }, { "meterOff1", 8 }, { "meterGr2", 8 }, { "meterIn2", 8 },
        { "meterOut2", 8 }, { "meterOff2", 8 }, { "xfrmOut", 8 }, { "outputTubeOut", 8 } };
    for (const auto& [id, frame] : defaults)
    {
        const auto& part = *art->part (id);
        const auto image = art->image (part, frame, 2);
        double difference = 0;
        int pixels = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (const auto a = image.getPixelAt (x, y); a.getAlpha() == 255)
                {
                    const auto b = base.getPixelAt (part.bounds.getX() * 2 + x, part.bounds.getY() * 2 + y);
                    difference += std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue());
                    ++pixels;
                }
        CAPTURE (id, difference / (3 * pixels));
        REQUIRE (pixels > 200);
        CHECK (difference / (3 * pixels) < 3.0);
    }
}

TEST_CASE ("Lit legends show only while they apply", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    const auto shown = [&panel] (const char* part)
    {
        auto* patch = panel.findPatch (part);
        REQUIRE (patch != nullptr);
        return patch->isVisible();
    };
    CHECK (shown ("lit_meterGr1"));
    CHECK_FALSE (shown ("lit_meterIn1"));
    CHECK_FALSE (shown ("lit_channelName1"));
    CHECK_FALSE (shown ("lit_stereoLink"));
    set (processor, CompressorParameters::controlLinkId, 0.0f); // Each meter its own view.
    click (*panel.findToggle ("meterIn1"));
    CHECK_FALSE (shown ("lit_meterGr1"));
    CHECK (shown ("lit_meterIn1"));
    CHECK (shown ("lit_meterGr2"));
    set (processor, "channelMode", 5.0f); // M/S Var.
    panel.updateDisplays();
    CHECK (shown ("lit_channelName1"));
    CHECK (shown ("lit_channelName2"));
    CHECK (shown ("lit_stereoLink"));
}

TEST_CASE ("STEREO LINK's print is as bright whether it applies or not; its lamp tells", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    const auto brightest = [&] (float mode, juce::Rectangle<int> area)
    {
        set (processor, "channelMode", mode);
        panel.updateDisplays();
        const auto picture = panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f);
        auto most = 0.0f;
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x) most = std::max (most, picture.getPixelAt (x, y).getPerceivedBrightness());
        return most;
    };
    // The name, its 0 and its 100.
    for (const juce::Rectangle<int> print : { juce::Rectangle<int> (210, 466, 64, 12), { 200, 571, 10, 12 }, { 270, 571, 18, 12 } })
    {
        CAPTURE (print.toString());
        const auto off = brightest (0.0f, print), on = brightest (2.0f, print);
        CHECK (off > 0.6f);
        CHECK (std::abs (on - off) < 0.08f);
    }
    const juce::Rectangle<int> lamp (240, 481, 4, 4);
    CHECK (brightest (2.0f, lamp) > brightest (0.0f, lamp) + 0.3f);
}

TEST_CASE ("At the plugin's defaults every control shows its approved default frame", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    CHECK (panel.getWidth() == 1320);
    CHECK (panel.getHeight() == 672);
    juce::SharedResourcePointer<PanelArt::Library> art;
    int checked = 0;
    if (const auto* fixture = art->layout()["default_fixture"].getArray())
        for (const auto& entry : *fixture)
        {
            const auto id = entry["id"].toString();
            if (entry.hasProperty ("frame"))
            {
                auto* knob = panel.findKnob (id);
                REQUIRE (knob != nullptr);
                CAPTURE (id);
                CHECK (knob->currentFrame() == static_cast<int> (entry["frame"]));
                ++checked;
            }
            else
                CHECK (panel.findToggle (id) != nullptr);
        }
    CHECK (checked == 25);
    // Stage switches are down in circuit, GR is the meter's first view.
    CHECK (panel.findToggle ("xfrmOut")->currentFrame() == 8);
    CHECK (panel.findToggle ("meterGr1")->currentFrame() == 0);
    CHECK (panel.findToggle ("meterIn1")->currentFrame() == 8);
    CHECK (panel.channelName (0) == "L");
    CHECK_FALSE (panel.stereoLinkActive());
}

TEST_CASE ("Knobs read the printed scales and drive their parameters", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);

    SECTION ("Threshold's 0 to 10 face, clockwise compressing more")
    {
        auto* knob = panel.findKnob ("threshold");
        REQUIRE (knob != nullptr);
        knob->setValue (1.0, juce::sendNotificationSync);
        CHECK (get (processor, "threshold") == Catch::Approx (-40.0f).margin (0.01f));
        knob->setValue (0.0, juce::sendNotificationSync);
        CHECK (get (processor, "threshold") == Catch::Approx (0.0f).margin (0.01f));
        set (processor, "threshold", -20.0f);
        CHECK (knob->getValue() == Catch::Approx (0.5).margin (0.001));
    }

    SECTION ("Release's log scale lands on its printed values")
    {
        auto* knob = panel.findKnob ("release");
        REQUIRE (knob != nullptr);
        // 500 ms is printed at +27 degrees.
        knob->setValue ((27.0 + 135.0) / 270.0, juce::sendNotificationSync);
        CHECK (get (processor, "release") == Catch::Approx (500.0f).margin (1.0f));
        set (processor, "release", 1000.0f);
        CHECK (knob->currentFrame() == PanelArt::Library::frameForDegrees (81.0f));
    }

    SECTION ("Detented controls step through their choices")
    {
        auto* mode = panel.findKnob ("channelMode");
        REQUIRE (mode != nullptr);
        set (processor, "channelMode", 4.0f);
        CHECK (mode->currentFrame() == 102);
        mode->setValue (0.4, juce::sendNotificationSync);
        CHECK (get (processor, "channelMode") == Catch::Approx (2.0f));
        panel.updateDisplays();
        CHECK (panel.stereoLinkActive());
        auto* filter = panel.findKnob ("scFilter2");
        REQUIRE (filter != nullptr);
        set (processor, CompressorParameters::controlLinkId, 0.0f);
        set (processor, CompressorParameters::scFilter2Id, 6.0f);
        panel.updateDisplays();
        CHECK (filter->currentFrame() == 110);
        filter->setValue (1.0, juce::sendNotificationSync);
        CHECK (filter->currentFrame() == 128);
        CHECK (processor.getSidechainFilter (1) == SidechainEq::userMode);
        CHECK_FALSE (panel.isPanelVisible (FrontPanel::FoldOut::sidechainEq)); // USER opens nothing.
        filter->setValue (1.0 / 7.0, juce::sendNotificationSync);
        CHECK (processor.getSidechainFilter (1) == 1);
        CHECK (processor.getSidechainFilter (0) == 0);
    }

    SECTION ("Per-channel Calibration has its own trim")
    {
        set (processor, CompressorParameters::controlLinkId, 0.0f);
        auto* trim = panel.findKnob ("calibration2");
        REQUIRE (trim != nullptr);
        trim->setValue (1.0, juce::sendNotificationSync);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        CHECK (get (processor, "calibration2") == Catch::Approx (24.0f));
        CHECK (get (processor, "calibration") == Catch::Approx (0.0f).margin (1.0e-4));
    }

    SECTION ("Each channel's DC Threshold has its own trim, straight up at 5")
    {
        set (processor, CompressorParameters::controlLinkId, 0.0f);
        auto* trim = panel.findKnob ("dcThreshold2");
        REQUIRE (trim != nullptr);
        CHECK (trim->currentFrame() == 64);
        trim->setValue (1.0, juce::sendNotificationSync);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        CHECK (get (processor, "dcThreshold2") == Catch::Approx (10.0f));
        CHECK (get (processor, "dcThreshold") == Catch::Approx (5.0f));
        set (processor, "dcThreshold", 2.5f);
        CHECK (panel.findKnob ("dcThreshold")->getValue() == Catch::Approx (0.25));
    }
}

TEST_CASE ("DC Threshold and Calibration show their value above the trim while it is moved", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    auto& tag = panel.getValueTag();
    CHECK (tag.shownFor() == nullptr);
    juce::SharedResourcePointer<PanelArt::Library> art;
    for (const juce::String id : { "calibration", "calibration2", "dcThreshold", "dcThreshold2" })
    {
        const auto dc = id.startsWith ("dc");
        const juce::String channel (id.endsWith ("2") ? "2" : "");
        auto* trim = panel.findKnob (id);
        REQUIRE (trim != nullptr);
        CAPTURE (id);
        trim->setValue (0.73, juce::sendNotificationSync);
        CHECK (tag.shownFor() == trim);
        CHECK (tag.getText() == (dc ? "7.3" : "+11.0"));
        // Right above it, clear of the trim, its caption and the knobs beside it, and no
        // obstacle to the mouse.
        CHECK (tag.getBounds().getCentreX() == trim->getBounds().getCentreX());
        CHECK (tag.getBottom() < trim->getY());
        for (const auto* neighbour : { "input", "threshold" })
            CHECK_FALSE (tag.getBounds().intersects (panel.findKnob (neighbour + channel)->getBounds()));
        CHECK_FALSE (tag.getBounds().intersects (panel.findKnob ((dc ? "calibration" : "dcThreshold") + channel)->getBounds()));
        // Nor over anything printed: a digit is about 4 by 9, a caption's letters 5 by 9.
        for (const auto& op : *art->layout()["scenes"]["default"].getArray())
            if (op["op"].toString() == "text")
            {
                const auto words = op["text"].toString();
                const auto printed = juce::Rectangle<float> (4.0f * static_cast<float> (words.length()), 9.0f)
                                         .withCentre ({ static_cast<float> (static_cast<double> (op["anchor"][0])), static_cast<float> (static_cast<double> (op["anchor"][1])) });
                CAPTURE (words);
                CHECK_FALSE (tag.getBounds().toFloat().intersects (printed));
            }
        CHECK_FALSE (tag.hitTest (tag.getWidth() / 2, tag.getHeight() / 2));
    }
    // It stays a moment, following the value, then goes.
    const auto now = juce::Time::getMillisecondCounterHiRes();
    set (processor, "dcThreshold2", 4.0f);
    tag.update (now + 0.5 * ValueTag::lingerMs);
    CHECK (tag.getText() == "4.0");
    tag.update (now + 2.0 * ValueTag::lingerMs);
    CHECK (tag.shownFor() == nullptr);
    // Automation alone doesn't bring it up, nor do the other controls.
    set (processor, "dcThreshold", 9.0f);
    panel.findKnob ("threshold")->setValue (0.5, juce::sendNotificationSync);
    CHECK (tag.shownFor() == nullptr);
}

TEST_CASE ("Switches and the top bar drive the plugin", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);

    SECTION ("Stage switches go up when the stage is out")
    {
        auto* tube = panel.findToggle ("outputTubeOut");
        REQUIRE (tube != nullptr);
        tube->setToggleState (true, juce::sendNotificationSync);
        CHECK (get (processor, BaParameters::outputTubeOut.id) > 0.5f);
        CHECK (tube->restingFrame() == 0);
    }

    SECTION ("OFF beside each meter takes out that channel's compression alone, unlinked")
    {
        set (processor, CompressorParameters::controlLinkId, 0.0f);
        auto* off = panel.findToggle ("meterOff2");
        REQUIRE (off != nullptr);
        CHECK_FALSE (off->getToggleState());
        click (*off);
        CHECK (off->getToggleState());
        CHECK (get (processor, "compOff2") > 0.5f);
        CHECK (get (processor, "compOff") < 0.5f);
        CHECK (panel.meterSource (1) == 0);
        set (processor, "compOff", 1.0f);
        CHECK (panel.findToggle ("meterOff1")->getToggleState());
    }

    SECTION ("With Control Link on, a click on a meter's switch moves both channels'")
    {
        click (*panel.findToggle ("meterOff2"));
        for (const auto* id : { "compOff", "compOff2" }) CHECK (get (processor, id) > 0.5f);
        for (const auto* id : { "meterOff1", "meterOff2" }) CHECK (panel.findToggle (id)->getToggleState());
        for (const auto* id : { "meterOff1", "meterGr1" }) CHECK (panel.findToggle (id)->isToggleable());
        click (*panel.findToggle ("meterOff1"));
        for (const auto* id : { "compOff", "compOff2" }) CHECK (get (processor, id) < 0.5f);

        click (*panel.findToggle ("meterIn1"));
        CHECK (panel.meterSource (0) == 1);
        CHECK (panel.meterSource (1) == 1);
        CHECK (panel.findToggle ("meterIn2")->getToggleState());
        CHECK (panel.findPatch ("lit_meterIn2")->isVisible());

        // Linking channels that differ moves nothing; the next click brings them together.
        set (processor, CompressorParameters::controlLinkId, 0.0f);
        click (*panel.findToggle ("meterOut2"));
        click (*panel.findToggle ("meterOff2"));
        CHECK (panel.meterSource (0) == 1);
        click (*panel.findButton ("controlLink"));
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        CHECK (panel.meterSource (0) == 1);
        CHECK (get (processor, "compOff") < 0.5f);
        CHECK (get (processor, "compOff2") > 0.5f);

        // Neither does opening a session, nor automating one channel.
        juce::MemoryBlock block;
        processor.getStateInformation (block);
        PluginProcessor restored;
        FrontPanel restoredPanel (restored);
        restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        restoredPanel.updateDisplays();
        CHECK (restoredPanel.meterSource (0) == 1);
        CHECK (restoredPanel.meterSource (1) == 2);
        CHECK (restoredPanel.findToggle ("meterOut2")->getToggleState());
        CHECK (get (restored, "compOff") < 0.5f);
        CHECK (get (restored, "compOff2") > 0.5f);
        set (restored, "compOff", 1.0f);
        set (restored, "compOff2", 0.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        CHECK (get (restored, "compOff") > 0.5f);
        CHECK (get (restored, "compOff2") < 0.5f);
        CHECK (restoredPanel.findToggle ("meterOff1")->getToggleState());
        CHECK_FALSE (restoredPanel.findToggle ("meterOff2")->getToggleState());

        click (*panel.findToggle ("meterOff1"));
        click (*panel.findToggle ("meterGr1"));
        for (const auto* id : { "compOff", "compOff2" }) CHECK (get (processor, id) > 0.5f);
        for (const int ch : { 0, 1 }) CHECK (panel.meterSource (ch) == 0);
    }

    SECTION ("Comp Mix, Tube Drive and Xfrm Drive move their parameters")
    {
        for (const auto* id : { "compMix", "tubeDrive", "xfrmDrive" })
        {
            CAPTURE (id);
            auto* knob = panel.findKnob (id);
            REQUIRE (knob != nullptr);
            CHECK (knob->getValue() == Catch::Approx (juce::String (id) == "compMix" ? 1.0 : 0.0).margin (1.0e-6));
            knob->setValue (0.25, juce::sendNotificationSync);
            CHECK (get (processor, id) == Catch::Approx (25.0f).margin (0.1f));
        }
    }

    SECTION ("One meter view at a time, saved with the session")
    {
        set (processor, CompressorParameters::controlLinkId, 0.0f);
        click (*panel.findToggle ("meterOut2"));
        CHECK (panel.meterSource (1) == 2);
        CHECK (panel.findToggle ("meterOut2")->getToggleState());
        CHECK_FALSE (panel.findToggle ("meterGr2")->getToggleState());
        CHECK (panel.meterSource (0) == 0);
        juce::MemoryBlock block;
        processor.getStateInformation (block);
        PluginProcessor restored;
        restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
        FrontPanel restoredPanel (restored);
        CHECK (restoredPanel.meterSource (1) == 2);
    }

    SECTION ("Top-bar buttons")
    {
        click (*panel.findButton ("monitor2"));
        CHECK (get (processor, BaParameters::monitorId) == Catch::Approx (2.0f));
        CHECK (panel.findButton ("monitor2")->isLit());
        CHECK_FALSE (panel.findButton ("monitor0")->isLit());

        CHECK (panel.findButton ("bypass")->isLit());
        click (*panel.findButton ("bypass"));
        CHECK (get (processor, BaParameters::bypass.id) > 0.5f);
        CHECK_FALSE (panel.findButton ("bypass")->isLit());

        click (*panel.findButton ("controlLink"));
        CHECK (get (processor, CompressorParameters::controlLinkId) < 0.5f);
    }

    SECTION ("The oversampling menu sets the engine's oversampling")
    {
        processor.prepareToPlay (48000.0, 512);
        PanelArt::Library art;
        const auto& spec = art.layout()["menu"];
        REQUIRE (spec["texts"].size() == OversamplingChoice::count);
        for (int i = 0; i < OversamplingChoice::count; ++i)
            CHECK (spec["texts"][i]["text"].toString() == OversamplingChoice::names[static_cast<std::size_t> (i)]);
        auto* menu = panel.findChildWithID ("oversamplingMenu");
        REQUIRE (menu != nullptr);
        for (const auto& [row, latency] : { std::pair { 5, 52 }, { 1, 0 }, { 0, 48 } })
        {
            CAPTURE (row);
            click (*panel.findButton ("oversampling"));
            CHECK (menu->isVisible());
            const juce::Point<float> at { 60.0f, static_cast<float> (static_cast<double> (spec["row_top"]) + static_cast<double> (spec["row_pitch"]) * (row + 0.5)) };
            const auto now = juce::Time::getCurrentTime();
            menu->mouseUp ({ juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, menu, menu, now, at, now, 1, false });
            CHECK_FALSE (menu->isVisible());
            CHECK (processor.getOversampling() == row);
            CHECK (processor.getLatencySamples() == latency);
        }
    }

    SECTION ("IN opens a popover with its own knob")
    {
        CHECK (panel.openPopover() == nullptr);
        click (*panel.findButton ("inGain"));
        auto* popover = panel.openPopover();
        REQUIRE (popover != nullptr);
        CHECK (panel.getLocalBounds().contains (popover->getBounds()));
        CHECK (panel.findButton ("inGain")->isLit());
        auto* knob = dynamic_cast<PanelKnob*> (popover->findChildWithID ("popoverKnob"));
        REQUIRE (knob != nullptr);
        knob->setValue (0.75, juce::sendNotificationSync);
        CHECK (get (processor, BaParameters::inGain.id) == Catch::Approx (12.0f).margin (0.1f));
        click (*panel.findButton ("inGain"));
        CHECK (panel.openPopover() == nullptr);
    }
}

TEST_CASE ("The displays follow gain reduction, levels and the channel mode", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    set (processor, "channelMode", 1.0f); // L/R Unlinked, so only the left compresses.
    set (processor, "threshold", -30.0f);
    processor.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    for (int block = 0; block < 94; ++block)
    {
        juce::AudioBuffer<float> b (2, 512);
        for (int n = 0; n < 512; ++n)
        {
            b.setSample (0, n, 0.5f * static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (block * 512 + n) / 48000.0)));
            b.setSample (1, n, 0.0f);
        }
        processor.processBlock (b, midi);
    }
    FrontPanel panel (processor);
    for (int i = 0; i < 20; ++i)
    {
        panel.updateDisplays();
        juce::Thread::sleep (20);
    }
    CHECK (panel.tube (0).getGlow() > 0.2f);
    CHECK (panel.tube (1).getGlow() == Catch::Approx (0.0f));
    // GR view: the left needle has moved down from 0 VU, toward the stop.
    CHECK (panel.vu (0).needleDegrees() < 35.0f);
    CHECK (panel.vu (1).needleDegrees() == Catch::Approx (35.0f).margin (0.5f));

    set (processor, "channelMode", 4.0f);
    panel.updateDisplays();
    CHECK (panel.channelName (0) == "M");
    CHECK (panel.channelName (1) == "S");

    // The inside view shows the same: the left gain tube's light, and M and S.
    panel.setInsideVisible (true);
    const auto shows = [&panel] (const char* part)
    {
        const auto* layer = panel.getInside().findChildWithID (part);
        REQUIRE (layer != nullptr);
        return layer->isVisible();
    };
    CHECK (shows ("inside_glow1"));
    CHECK_FALSE (shows ("inside_glow2"));
    CHECK (shows ("inside_ms1"));
    CHECK (shows ("inside_ms2"));
    set (processor, "channelMode", 1.0f);
    panel.updateDisplays();
    CHECK_FALSE (shows ("inside_ms1"));
    CHECK_FALSE (shows ("inside_ms2"));
}

TEST_CASE ("The plugin's built-in data files carry no folder paths from the maker's computer", "[frontpanel]")
{
    int dataFiles = 0;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String file (BinaryData::originalFilenames[i]);
        if (file.endsWithIgnoreCase (".frames"))
        {
            // Pictures, whose metadata could name a folder too.
            int size = 0;
            const auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
            const std::string_view bytes (data, static_cast<std::size_t> (size));
            CAPTURE (file);
            for (const auto* path : { "/Users/", "/home/", "/private/" })
                CHECK (bytes.find (path) == std::string_view::npos);
        }
        if (! file.endsWithIgnoreCase (".json") && ! file.endsWithIgnoreCase (".txt") && ! file.endsWithIgnoreCase (".svg"))
            continue;
        int size = 0;
        const auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        REQUIRE (data != nullptr);
        const auto text = juce::String::fromUTF8 (data, size);
        CAPTURE (file);
        for (const auto* path : { "/Users/", "/home/", ":\\Users\\" })
            CHECK_FALSE (text.contains (path));
        ++dataFiles;
    }
    CHECK (dataFiles >= 2);
}

TEST_CASE ("A full repaint of the panel is quick", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    (void) panel.createComponentSnapshot (panel.getLocalBounds(), true, 2.0f); // Decodes the art.
    const auto start = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 5; ++i)
        (void) panel.createComponentSnapshot (panel.getLocalBounds(), true, 2.0f);
    const auto perPaint = (juce::Time::getMillisecondCounterHiRes() - start) / 5.0;
    CAPTURE (perPaint);
    CHECK (perPaint < 250.0);
}

TEST_CASE ("Editor shows the front panel, with every parameter one click away", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* panel = findPanel (*editor);
    juce::GenericAudioProcessorEditor* all = nullptr;
    juce::Component* view = nullptr; // What it is in.
    for (auto* child : editor->getChildren())
        for (auto* inside : child->getChildren())
            if (auto* found = dynamic_cast<juce::GenericAudioProcessorEditor*> (inside))
            {
                all = found;
                view = child;
            }
    auto* toggle = dynamic_cast<juce::Button*> (editor->findChildWithID ("allParametersToggle"));
    REQUIRE (panel != nullptr);
    REQUIRE (all != nullptr);
    REQUIRE (toggle != nullptr);
    CHECK (editor->isResizable());
    CHECK (editor->getWidth() == 1320);
    CHECK (editor->getHeight() == 672 + PluginEditor::devBarHeight);
    CHECK (panel->isVisible());
    CHECK_FALSE (view->isVisible());
    CHECK (view->getBounds() == panel->getBounds());
    CHECK (all->getBounds() == view->getLocalBounds());
    CHECK_FALSE (toggle->getBounds().intersects (panel->getBounds()));
    click (*toggle);
    CHECK_FALSE (panel->isVisible());
    CHECK (view->isVisible());
    CHECK (all->isVisible());
    // JUCE keeps an editor's own transform to itself.
    dynamic_cast<PluginEditor&> (*editor).setWindowScale (0.75);
    CHECK (all->getTransform().isIdentity());
    CHECK (editor->getLocalArea (all, all->getLocalBounds()).getWidth() == 990);
    dynamic_cast<PluginEditor&> (*editor).setWindowScale (1.0); // Remembered for the next.
}

TEST_CASE ("The product editor is only the finished GUI", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    PluginEditor editor (processor, PluginEditor::Edition::product);
    CHECK (editor.getWidth() == 1320);
    CHECK (editor.getHeight() == 672);
    for (auto* id : { "allParametersToggle", "voicingToggle", "voicingStageOutput", "transformerVoicingPanel" })
        CHECK (editor.findChildWithID (id) == nullptr);
    auto panels = 0;
    for (auto* child : editor.getChildren())
    {
        CHECK (dynamic_cast<juce::GenericAudioProcessorEditor*> (child) == nullptr);
        for (auto* inside : child->getChildren()) CHECK (dynamic_cast<juce::GenericAudioProcessorEditor*> (inside) == nullptr);
        if (auto* panel = dynamic_cast<FrontPanel*> (child); panel != nullptr && panel->isVisible())
            ++panels;
    }
    CHECK (panels == 1);
}
