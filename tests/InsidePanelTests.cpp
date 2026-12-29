#include <FrontPanel.h>
#include <PluginEditor.h>
#include <catch2/catch_test_macros.hpp>

namespace
{
struct Unit
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel { processor };
    InsidePanel& inside { panel.getInside() };

    void set (const juce::String& id, float value)
    {
        auto& p = processor.getRangedParameter (id);
        p.setValueNotifyingHost (p.convertTo0to1 (value));
        panel.updateDisplays();
    }
    static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at)
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, at, now, 1, false };
    }
    void click (juce::Point<float> at)
    {
        inside.mouseMove (mouse (inside, at));
        inside.mouseDown (mouse (inside, at));
        inside.mouseUp (mouse (inside, at));
    }
    void click (const juce::String& position) { click (inside.areaOf (position).toFloat().getCentre()); }
    juce::Component& layer (const juce::String& part) const
    {
        auto* found = inside.findChildWithID (part);
        REQUIRE (found != nullptr);
        return *found;
    }
    juce::Image picture (float scale = 1.0f) { return panel.createComponentSnapshot (panel.getLocalBounds(), true, scale); }
    void chooseRow (int row)
    {
        auto* menu = dynamic_cast<PanelMenu*> (panel.findChildWithID ("panelsMenu"));
        REQUIRE (menu != nullptr);
        static_cast<juce::Component*> (menu)->mouseUp (mouse (*menu, menu->rowCentre (row)));
    }
};

const std::array<const char*, 14> allPositions { "inputIron1", "gainTube1", "ampTube1", "airTube1", "outputTube1", "outputIron1",
    "inputIron2", "gainTube2", "ampTube2", "airTube2", "outputTube2", "outputIron2", "powerSupply", "sidechain" };

double brightness (const juce::Image& image, juce::Rectangle<int> area)
{
    auto sum = 0.0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x) sum += static_cast<double> (image.getPixelAt (x, y).getPerceivedBrightness());
    return sum / (area.getWidth() * area.getHeight());
}
}

TEST_CASE ("The inside view's art loads and lies on its chassis", "[inside]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::SharedResourcePointer<PanelArt::Library> art;
    const auto* chassis = art->part ("inside");
    REQUIRE (chassis != nullptr);
    const auto check = [&] (const juce::String& id, std::size_t frames, juce::Rectangle<int> within)
    {
        CAPTURE (id);
        const auto* part = art->part (id);
        REQUIRE (part != nullptr);
        CHECK (part->frames.size() == frames);
        CHECK (within.contains (part->bounds));
        for (const auto& frame : part->frames) CHECK (art->image (*part, frame.number, 2).getWidth() == part->bounds.getWidth() * 2);
    };
    const juce::Rectangle<int> panel (0, 0, 1320, 672);
    check ("inside", 1, panel);
    check ("inside_out", 3, chassis->bounds);
    for (const auto* id : { "inside_glow1", "inside_glow2" }) check (id, 2, chassis->bounds);
    for (const auto* id : { "inside_ms1", "inside_ms2" }) check (id, 1, chassis->bounds);
    for (const auto* id : allPositions) check (juce::String ("inside_line_") + id, juce::String (id).startsWith ("outputIron") ? 4 : 2, chassis->bounds);
    check ("key_frontPanel", 2, panel);
    check ("lit_panelsInside", 1, panel);
    check ("plate_partModel", 8, panel);
    check ("plate_partCard", 1, panel);
}

TEST_CASE ("The PANELS menu's INSIDE section swaps the controls for the inside view", "[inside]")
{
    Unit unit;
    auto& panel = unit.panel;
    CHECK_FALSE (unit.inside.isVisible());
    CHECK_FALSE (panel.findButton ("frontPanel")->isVisible());
    panel.findButton ("panels")->onClick();
    unit.chooseRow (2); // The heading.
    CHECK_FALSE (unit.inside.isVisible());
    unit.chooseRow (3);
    CHECK (unit.inside.isVisible());
    CHECK (panel.findChildWithID ("panelsMenu")->isVisible()); // Its rows are switches.
    CHECK_FALSE (panel.findKnob ("threshold")->isVisible());
    CHECK_FALSE (panel.vu (0).isVisible());
    CHECK_FALSE (panel.findButton ("controlLink")->isVisible()); // Covered, so out of the keyboard's reach too.
    CHECK (panel.findButton ("bypass")->isVisible());
    CHECK (panel.ledBay().isVisible());
    CHECK (panel.getHeight() == 672);
    // The fold-outs still open below it.
    unit.chooseRow (0);
    CHECK (unit.inside.isVisible());
    CHECK (panel.getHeight() == 836);
    unit.chooseRow (0);

    unit.chooseRow (3);
    CHECK_FALSE (unit.inside.isVisible());
    CHECK (panel.findKnob ("threshold")->isVisible());

    // It is part of the session, and the FRONT PANEL key leads back.
    panel.setInsideVisible (true);
    juce::MemoryBlock block;
    unit.processor.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    FrontPanel again (restored);
    CHECK (again.getInside().isVisible());
    REQUIRE (again.findButton ("frontPanel")->isVisible());
    again.findButton ("frontPanel")->onClick();
    CHECK_FALSE (again.getInside().isVisible());
    CHECK (again.vu (1).isVisible());
    CHECK (again.findButton ("controlLink")->isVisible());
}

TEST_CASE ("Opening the inside and its cards changes no parameter", "[inside]")
{
    Unit unit;
    const auto values = [&]
    {
        std::vector<float> all;
        for (auto* p : unit.processor.getParameters()) all.push_back (p->getValue());
        return all;
    };
    const auto before = values();
    const auto unitBefore = unit.processor.getUnitVoicing().toJson(), gainBefore = unit.processor.getGainTubeVoicing().toJson();
    unit.panel.setInsideVisible (true);
    for (const auto* id : allPositions) unit.click (id);
    CHECK (values() == before);
    CHECK (unit.processor.getUnitVoicing().toJson() == unitBefore);
    CHECK (unit.processor.getGainTubeVoicing().toJson() == gainBefore);
}

TEST_CASE ("A click on a part opens its card beside it, for left and right alike", "[inside]")
{
    Unit unit;
    unit.panel.setInsideVisible (true);
    auto& inside = unit.inside;
    for (const auto* id : allPositions)
    {
        CAPTURE (id);
        unit.click (id);
        CHECK (inside.openPosition() == id);
        CHECK (inside.getCard().isVisible());
        // The card's shadow may lie over the part, its plate may not.
        const auto plate = juce::BorderSize<int> (16, 22, 30, 28).subtractedFrom (inside.getCard().getBounds());
        CHECK_FALSE (plate.intersects (inside.areaOf (id)));
        CHECK (inside.getLocalBounds().contains (plate));
    }
    unit.click ("gainTube1");
    CHECK (unit.layer ("inside_line_gainTube1").isVisible());
    CHECK (unit.layer ("inside_line_gainTube2").isVisible());
    CHECK_FALSE (unit.layer ("inside_line_ampTube1").isVisible());
    // Under the mouse, another part and its twin are outlined too.
    inside.mouseMove (Unit::mouse (inside, inside.areaOf ("airTube2").toFloat().getCentre()));
    CHECK (unit.layer ("inside_line_airTube1").isVisible());
    CHECK (unit.layer ("inside_line_airTube2").isVisible());
    inside.mouseExit (Unit::mouse (inside, {}));
    CHECK_FALSE (unit.layer ("inside_line_airTube1").isVisible());

    unit.click ("gainTube1"); // Again: it closes.
    CHECK_FALSE (inside.getCard().isVisible());
    unit.click ("sidechain");
    unit.click (juce::Point<float> { 700.0f, 270.0f }); // Bare chassis.
    CHECK_FALSE (inside.getCard().isVisible());
    unit.click ("sidechain");
    dynamic_cast<juce::Button*> (inside.getCard().findChildWithID ("partClose"))->onClick();
    CHECK_FALSE (inside.getCard().isVisible());
    unit.click ("sidechain");
    unit.panel.setInsideVisible (false);
    unit.panel.setInsideVisible (true);
    CHECK_FALSE (inside.getCard().isVisible());
}

TEST_CASE ("The gain tubes light the chassis, each for its own channel", "[inside]")
{
    Unit unit;
    unit.panel.setInsideVisible (true);
    auto& inside = unit.inside;
    CHECK_FALSE (unit.layer ("inside_glow1").isVisible());
    const auto look = [&] (float first, float second)
    {
        inside.update ({ { first, second }, false, false, false, 1 });
        return inside.createComponentSnapshot (inside.getLocalBounds(), true, 1.0f);
    };
    const auto left = inside.areaOf ("gainTube1"), right = inside.areaOf ("gainTube2");
    const auto rest = look (0.0f, 0.0f);
    auto last = brightness (rest, left);
    for (const auto glow : { 0.25f, 0.5f, 0.75f, 1.0f })
    {
        const auto now = look (glow, 0.0f);
        CHECK (brightness (now, left) > last + 0.002);
        CHECK (std::abs (brightness (now, right) - brightness (rest, right)) < 0.01);
        last = brightness (now, left);
    }
    CHECK (brightness (look (0.0f, 1.0f), right) > brightness (rest, right) + 0.01);
    CHECK (std::abs (brightness (look (0.0f, 0.0f), left) - brightness (rest, left)) < 1.0e-9);
}

TEST_CASE ("The inside view with everything lit fits the art cache, at the largest size", "[inside]")
{
    Unit unit;
    unit.panel.setInsideVisible (true);
    unit.set (BaParameters::outputTubeOut.id, 1.0f);
    unit.set (BaParameters::xfrmOut.id, 1.0f);
    unit.inside.openCard ("outputIron1");
    unit.inside.mouseMove (Unit::mouse (unit.inside, unit.inside.areaOf ("powerSupply").toFloat().getCentre()));
    unit.inside.update ({ { 1.0f, 1.0f }, true, true, true, 1 });
    (void) unit.picture (3.0f);
    juce::SharedResourcePointer<PanelArt::Library> art;
    const auto decoded = art->framesDecoded();
    (void) unit.picture (3.0f);
    CHECK (art->framesDecoded() == decoded);
}

TEST_CASE ("The UNIT No. plate shows the unit's number, whatever is taken out", "[inside]")
{
    Unit unit;
    unit.panel.setInsideVisible (true);
    const juce::Rectangle<int> plate (565, 316, 34, 16);
    const auto numbered = [&] (float number)
    {
        UnitVoicing::Values values;
        values[UnitVoicing::unitNumber] = number;
        unit.processor.getUnitVoicing().setCurrent (values);
        unit.panel.updateDisplays();
        return unit.picture().getClippedImage (plate).createCopy();
    };
    const auto same = [] (const juce::Image& a, const juce::Image& b)
    {
        for (int y = 0; y < a.getHeight(); ++y)
            for (int x = 0; x < a.getWidth(); ++x)
                if (std::abs (a.getPixelAt (x, y).getBrightness() - b.getPixelAt (x, y).getBrightness()) > 0.1f) return false;
        return true;
    };
    const auto first = numbered (1.0f);
    CHECK_FALSE (same (first, numbered (888.0f)));
    unit.set (BaParameters::outputTubeOut.id, 1.0f);
    CHECK (same (first, numbered (1.0f)));
}

TEST_CASE ("TUBE OUT and XFRM OUT take the parts off the chassis", "[inside]")
{
    Unit unit;
    unit.panel.setInsideVisible (true);
    auto& out = unit.layer ("inside_out");
    CHECK_FALSE (out.isVisible());
    const auto fitted = unit.picture();
    const auto tube = unit.inside.areaOf ("outputTube1").translated (0, 48), iron = unit.inside.areaOf ("outputIron1").translated (0, 48);
    const auto differs = [&] (juce::Rectangle<int> area)
    {
        const auto now = unit.picture();
        auto sum = 0.0;
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                sum += static_cast<double> (std::abs (now.getPixelAt (x, y).getBrightness() - fitted.getPixelAt (x, y).getBrightness()));
        return sum / (area.getWidth() * area.getHeight());
    };
    unit.set (BaParameters::outputTubeOut.id, 1.0f);
    CHECK (out.isVisible());
    const auto tubeGone = differs (tube), ironDimmed = differs (iron); // It loses the tube's light.
    CHECK (tubeGone > 0.05);
    unit.set (BaParameters::xfrmOut.id, 1.0f);
    CHECK (differs (iron) > 2.0 * ironDimmed);
    unit.set (BaParameters::outputTubeOut.id, 0.0f);
    CHECK (differs (iron) > 2.0 * ironDimmed);
    CHECK (differs (tube) < 0.5 * tubeGone);
    unit.set (BaParameters::xfrmOut.id, 0.0f);
    CHECK_FALSE (out.isVisible());
}
