#include <FrontPanel.h>
#include <PluginEditor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace
{
using FoldOut = FrontPanel::FoldOut;

struct Unit
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel { processor };

    void click (PanelButton& button)
    {
        REQUIRE (button.isEnabled());
        button.onClick();
        panel.updateDisplays();
    }
    // A mouse event at a place on a component, `from` where the button went down.
    static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool down = true)
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), at, down ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys(),
            0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, 1, at != from };
    }
    void choose (const juce::String& menuId, int row)
    {
        auto* menu = dynamic_cast<PanelMenu*> (panel.findChildWithID (menuId));
        REQUIRE (menu != nullptr);
        REQUIRE (menu->isVisible());
        const auto at = menu->rowCentre (row);
        static_cast<juce::Component*> (menu)->mouseUp (mouse (*menu, at, at, false));
        panel.updateDisplays();
    }
    void drag (juce::Point<float> from, juce::Point<float> to)
    {
        auto& graph = panel.getSidechainEq().graphArea();
        graph.mouseDown (mouse (graph, from, from));
        graph.mouseDrag (mouse (graph, to, from));
        graph.mouseUp (mouse (graph, to, from, false));
        panel.updateDisplays();
    }
    void pressBand (const juce::String& name, bool lamp = false)
    {
        auto* key = panel.getSidechainEq().findKey ("eqBand" + name);
        REQUIRE (key != nullptr);
        const juce::Point<float> at { lamp ? 16.0f : 36.0f, 14.0f };
        static_cast<juce::Component*> (key)->mouseDown (mouse (*key, at, at));
        static_cast<juce::Component*> (key)->mouseUp (mouse (*key, at, at, false));
        key->setState (juce::Button::buttonNormal);
        panel.updateDisplays();
    }
    float get (std::size_t channel, std::size_t band, SidechainEq::Field field)
    {
        auto& p = processor.getRangedParameter (SidechainEq::parameterId (channel, band, field));
        return p.convertFrom0to1 (p.getValue());
    }
    void set (const juce::String& id, float value)
    {
        auto& p = processor.getRangedParameter (id);
        p.setValueNotifyingHost (p.convertTo0to1 (value));
    }
};
}

TEST_CASE ("The PANELS menu shows and hides the fold-out panels, and the window follows", "[foldout]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor { new PluginEditor (processor, PluginEditor::Edition::product) };
    FrontPanel* found = nullptr;
    for (auto* child : editor->getChildren())
        if (auto* p = dynamic_cast<FrontPanel*> (child)) found = p;
    REQUIRE (found != nullptr);
    auto& panel = *found;
    auto& eq = panel.getSidechainEq();
    CHECK (editor->getHeight() == 672);
    CHECK_FALSE (panel.getVisualizer().isVisible());
    CHECK_FALSE (eq.isVisible());

    auto* menu = dynamic_cast<PanelMenu*> (panel.findChildWithID ("panelsMenu"));
    REQUIRE (menu != nullptr);
    panel.findButton ("panels")->onClick();
    CHECK (menu->isVisible());
    CHECK (panel.findButton ("panels")->isLit());
    const auto choose = [menu] (int row)
    {
        const auto at = menu->rowCentre (row);
        static_cast<juce::Component*> (menu)->mouseUp (Unit::mouse (*menu, at, at, false));
    };
    choose (1);
    CHECK (menu->isVisible()); // Both can be switched without opening it again.
    CHECK (editor->getHeight() == 672 + 220);
    CHECK (eq.getBounds() == juce::Rectangle<int> (0, 672, 1320, 220));
    choose (0);
    CHECK (editor->getHeight() == 1056);
    CHECK (panel.getVisualizer().getBounds() == juce::Rectangle<int> (0, 672, 1320, 164));
    CHECK (eq.getY() == 836);
    choose (1);
    CHECK (editor->getHeight() == 836);
    CHECK_FALSE (eq.isVisible());

    // One menu at a time.
    panel.findButton ("oversampling")->onClick();
    CHECK_FALSE (menu->isVisible());

    // It is part of the session.
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    PluginEditor dev (restored, PluginEditor::Edition::dev);
    CHECK (dev.getHeight() == 836 + PluginEditor::devBarHeight);
}

TEST_CASE ("The EQ's dropdown follows and sets the Filter, on both channels while linked", "[foldout][eq]")
{
    Unit unit;
    auto& panel = unit.panel;
    auto& eq = panel.getSidechainEq();
    unit.set (CompressorParameters::controlLinkId, 0.0f);
    panel.setPanelVisible (FoldOut::sidechainEq, true);
    CHECK (eq.filterPosition() == 0);
    // A fixed filter: nothing to adjust.
    CHECK_FALSE (eq.findKey ("eqBand1")->isEnabled());
    CHECK_FALSE (eq.findKey ("eqShapePeak")->isEnabled());
    CHECK_FALSE (eq.knob (SidechainEq::frequency).isEnabled());
    CHECK (eq.readout (SidechainEq::frequency).isEmpty());

    // Its curve is drawn all the same.
    const auto picture = [&eq] { return eq.createComponentSnapshot (eq.graphArea().getBounds(), true, 1.0f, juce::SoftwareImageType()); };
    const auto flat = picture();
    eq.chooseFilter (3);
    const auto tilt = picture();
    auto changed = 0;
    for (int y = 0; y < flat.getHeight(); ++y)
        for (int x = 0; x < flat.getWidth(); ++x) changed += flat.getPixelAt (x, y) != tilt.getPixelAt (x, y) ? 1 : 0;
    CHECK (changed > 2000);
    eq.chooseFilter (0);

    unit.click (*eq.findKey ("eqMode"));
    CHECK (eq.findKey ("eqMode")->isLit());
    auto* menu = panel.findChildWithID ("eqMenu");
    REQUIRE (menu != nullptr);
    CHECK (menu->getBounds().getBottom() == eq.getY()); // Upward, clear of the panel.
    unit.choose ("eqMenu", 7);
    CHECK_FALSE (menu->isVisible());
    CHECK (unit.processor.getSidechainFilter (0) == SidechainEq::userMode);
    CHECK (unit.processor.getSidechainFilter (1) == SidechainEq::userMode);
    CHECK (panel.findKnob ("scFilter")->currentFrame() == 128);
    CHECK (eq.findKey ("eqBand1")->isEnabled());
    CHECK (eq.readout (SidechainEq::frequency) == "100 Hz");
    CHECK (eq.readout (SidechainEq::gain) == "0.0 dB");
    CHECK (eq.readout (SidechainEq::q) == "1.00");

    // One channel on USER is enough to work on the EQ they share.
    unit.processor.setSidechainFilter (0, 0);
    panel.updateDisplays();
    CHECK (eq.filterPosition() == SidechainEq::userMode);
    CHECK (eq.findKey ("eqBand1")->isEnabled());
    unit.processor.setSidechainFilter (0, SidechainEq::userMode);
    panel.updateDisplays();

    // Unlinked, only the channel on screen.
    unit.click (*eq.findKey ("eqLink"));
    unit.click (*eq.findKey ("eqChannel2"));
    unit.click (*eq.findKey ("eqMode"));
    unit.choose ("eqMenu", 3);
    CHECK (unit.processor.getSidechainFilter (0) == SidechainEq::userMode);
    CHECK (unit.processor.getSidechainFilter (1) == 3);
    CHECK_FALSE (eq.findKey ("eqBand1")->isEnabled());
}

TEST_CASE ("L/M, link and R/S choose whose EQ is on screen", "[foldout][eq]")
{
    Unit unit;
    auto& eq = unit.panel.getSidechainEq();
    unit.panel.setPanelVisible (FoldOut::sidechainEq, true);
    eq.chooseFilter (SidechainEq::userMode);
    auto &left = *eq.findKey ("eqChannel1"), &link = *eq.findKey ("eqLink"), &right = *eq.findKey ("eqChannel2");
    CHECK ((left.isLit() && link.isLit() && right.isLit()));
    unit.click (right); // Linked: one EQ, nothing to open.
    CHECK (eq.shownChannel() == 0);

    eq.knob (SidechainEq::gain).setValue (0.75, juce::sendNotificationSync);
    CHECK (unit.get (0, 1, SidechainEq::gain) == Catch::Approx (6.0f));
    unit.click (link);
    CHECK ((left.isLit() && ! link.isLit() && ! right.isLit()));
    CHECK (unit.get (1, 1, SidechainEq::gain) == Catch::Approx (6.0f)); // Nothing jumps.

    unit.click (right);
    CHECK ((! left.isLit() && right.isLit()));
    eq.knob (SidechainEq::gain).setValue (0.25, juce::sendNotificationSync);
    unit.panel.updateDisplays();
    CHECK (eq.readout (SidechainEq::gain) == juce::String::fromUTF8 ("\xe2\x88\x92" "6.0 dB"));
    CHECK (unit.get (0, 1, SidechainEq::gain) == Catch::Approx (6.0f));
    CHECK (unit.get (1, 1, SidechainEq::gain) == Catch::Approx (-6.0f));
    unit.click (left);
    CHECK (eq.readout (SidechainEq::gain) == "+6.0 dB");
    CHECK (eq.knob (SidechainEq::gain).getValue() == Catch::Approx (0.75));

    unit.click (right);
    unit.click (link); // Both take the one on screen.
    CHECK (unit.get (0, 1, SidechainEq::gain) == Catch::Approx (-6.0f));
    CHECK (eq.shownChannel() == 0);
}

TEST_CASE ("Bands are chosen, switched, shaped and dragged on the graph", "[foldout][eq]")
{
    Unit unit;
    unit.processor.prepareToPlay (48000.0, 512);
    auto& eq = unit.panel.getSidechainEq();
    unit.panel.setPanelVisible (FoldOut::sidechainEq, true);
    eq.chooseFilter (SidechainEq::userMode);

    SECTION ("Keys and lamps")
    {
        unit.pressBand ("3");
        CHECK (eq.selectedBand() == 3);
        CHECK (unit.get (0, 3, SidechainEq::on) > 0.5f);
        unit.pressBand ("3"); // The band already chosen: its switch.
        CHECK (unit.get (0, 3, SidechainEq::on) < 0.5f);
        unit.pressBand ("5", true); // A lamp switches at once.
        CHECK (eq.selectedBand() == 5);
        CHECK (unit.get (0, 5, SidechainEq::on) < 0.5f);
        eq.knob (SidechainEq::q).setValue (0.6, juce::sendNotificationSync);
        CHECK (unit.get (0, 5, SidechainEq::on) > 0.5f); // Turning a knob brings it in.
        unit.pressBand ("3"); // Still off; so does choosing its shape.
        CHECK (unit.get (0, 3, SidechainEq::on) < 0.5f);
        unit.click (*eq.findKey ("eqShapeLow"));
        CHECK (unit.get (0, 3, SidechainEq::on) > 0.5f);
        // A session loaded with the window open brings its band along.
        unit.processor.setPanelSetting ("eqBand", 6);
        unit.panel.updateDisplays();
        CHECK (eq.selectedBand() == 6);
        CHECK (eq.findKey ("eqBand6")->isLit());
        CHECK (eq.readout (SidechainEq::frequency) == "10.0 kHz");
        unit.pressBand ("Hp");
        CHECK_FALSE (eq.knob (SidechainEq::gain).isEnabled());
        CHECK_FALSE (eq.findKey ("eqShapeLow")->isEnabled());
        CHECK (eq.knob (SidechainEq::frequency).isEnabled());
        CHECK (eq.readout (SidechainEq::gain).isEmpty());
        CHECK (eq.readout (SidechainEq::frequency) == "40 Hz");
        CHECK (unit.get (0, 0, SidechainEq::on) < 0.5f); // Choosing it alone changes no sound.
    }

    SECTION ("Dots")
    {
        const auto from = eq.dotPosition (4);
        unit.drag (from, from + juce::Point<float> (0.0f, -23.5f));
        CHECK (eq.selectedBand() == 4);
        CHECK (unit.get (0, 4, SidechainEq::gain) == Catch::Approx (6.0f).margin (0.11));
        CHECK (unit.get (0, 4, SidechainEq::frequency) == Catch::Approx (1800.0f).epsilon (0.01));
        // A tenth of the width is a tenth of three decades.
        const auto next = eq.dotPosition (4);
        CHECK (next.getDistanceFrom (from + juce::Point<float> (0.0f, -23.5f)) < 1.5f);
        unit.drag (next, next + juce::Point<float> (114.0f, 0.0f));
        CHECK (unit.get (0, 4, SidechainEq::frequency) == Catch::Approx (1800.0f * std::pow (10.0f, 0.3f)).epsilon (0.01));
        CHECK (unit.get (0, 4, SidechainEq::gain) == Catch::Approx (6.0f).margin (0.11));

        // A shelf's dot follows the mouse too.
        unit.click (*eq.findKey ("eqShapeHigh"));
        const auto shelf = eq.dotPosition (4);
        unit.drag (shelf, shelf + juce::Point<float> (0.0f, -11.75f));
        CHECK (unit.get (0, 4, SidechainEq::gain) == Catch::Approx (12.0f).margin (0.11));
        CHECK (eq.dotPosition (4).getDistanceFrom (shelf + juce::Point<float> (0.0f, -11.75f)) < 2.0f);

        // The cuts only move sideways. HP is off, so its dot shows once it is chosen.
        unit.pressBand ("Hp");
        const auto cut = eq.dotPosition (0);
        unit.drag (cut, cut + juce::Point<float> (114.0f, 20.0f));
        CHECK (unit.get (0, 0, SidechainEq::frequency) == Catch::Approx (40.0f * std::pow (10.0f, 0.3f)).epsilon (0.02));
        CHECK (unit.get (0, 0, SidechainEq::on) > 0.5f);

        // The wheel narrows, a double click puts the band back.
        auto& graph = eq.graphArea();
        const auto at = eq.dotPosition (4);
        graph.mouseWheelMove (Unit::mouse (graph, at, at, false), { 0.0f, 0.5f, false, false, false });
        unit.panel.updateDisplays();
        CHECK (eq.selectedBand() == 4);
        CHECK (unit.get (0, 4, SidechainEq::q) > 1.2f);
        graph.mouseDoubleClick (Unit::mouse (graph, at, at));
        CHECK (unit.get (0, 4, SidechainEq::q) == Catch::Approx (1.0f));
        CHECK (unit.get (0, 4, SidechainEq::gain) == Catch::Approx (0.0f).margin (1.0e-4));
        CHECK (unit.get (0, 4, SidechainEq::frequency) == Catch::Approx (1800.0f).epsilon (0.001));
        CHECK (unit.get (0, 4, SidechainEq::shape) == Catch::Approx (1.0f));
    }

    SECTION ("A gesture open when the panel changes is closed")
    {
        struct Listener : juce::AudioProcessorParameter::Listener
        {
            void parameterValueChanged (int, float) override {}
            void parameterGestureChanged (int, bool starting) override { open += starting ? 1 : -1; }
            int open = 0;
        } listener;
        auto& p = unit.processor.getRangedParameter (SidechainEq::parameterId (0, 2, SidechainEq::frequency));
        p.addListener (&listener);
        auto& graph = eq.graphArea();
        const auto at = eq.dotPosition (2);
        graph.mouseDown (Unit::mouse (graph, at, at));
        CHECK (listener.open == 1);
        eq.chooseFilter (1);
        CHECK (listener.open == 0);
        graph.mouseDrag (Unit::mouse (graph, at + juce::Point<float> (50.0f, 0.0f), at));
        graph.mouseUp (Unit::mouse (graph, at, at, false));
        CHECK (listener.open == 0);
        CHECK (unit.get (0, 2, SidechainEq::frequency) == Catch::Approx (250.0f).epsilon (0.001));
        p.removeListener (&listener);
    }
}

TEST_CASE ("Closing the window with the Filter knob held lets go of it", "[foldout]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    struct Listener : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override { open += starting ? 1 : -1; }
        int open = 0;
    } listener;
    auto& filter = processor.getRangedParameter ("scFilter");
    filter.addListener (&listener);
    {
        FrontPanel panel (processor);
        panel.findKnob ("scFilter")->onDragStart();
        CHECK (listener.open == 1);
    }
    CHECK (listener.open == 0);
    filter.removeListener (&listener);
}

TEST_CASE ("The threshold line follows the Threshold knobs", "[foldout][visualizer]")
{
    Unit unit;
    unit.panel.setPanelVisible (FoldOut::visualizer, true);
    auto& view = unit.panel.getVisualizer();
    const auto heightOf = [] (float db) { return 47.0f - db / 48.0f * 88.0f; }; // The printed scale.
    const auto only = [&] (float db)
    {
        unit.panel.updateDisplays();
        const auto lines = view.thresholdLines();
        REQUIRE (lines.size() == 1);
        CHECK (lines[0].first == "THRESHOLD");
        CHECK (lines[0].second == Catch::Approx (heightOf (db)).margin (0.05));
    };
    unit.panel.findKnob ("threshold")->setValue (unit.panel.findKnob ("threshold")->getValue(), juce::sendNotificationSync);
    only (0.0f);
    unit.set ("threshold", -30.0f); // Ctrl Link brings R along.
    only (-30.0f);
    // What comes before the detector moves where it starts on the input's scale.
    unit.set ("input", 6.0f);
    only (-36.0f);
    unit.set ("calibration", -4.0f);
    only (-32.0f);
    // So does DC Threshold: up, it takes more level.
    unit.set ("dcThreshold", 10.0f);
    only (-23.0f);
    unit.set ("dcThreshold", 5.0f);
    only (-32.0f);

    // Two that differ, each with its name; then one at a time.
    unit.set (CompressorParameters::controlLinkId, 0.0f);
    unit.set ("input", 0.0f);
    unit.set ("calibration", 0.0f);
    unit.set ("input2", 0.0f);
    unit.set ("calibration2", 0.0f);
    unit.set ("threshold2", -12.0f);
    unit.panel.updateDisplays();
    auto lines = view.thresholdLines();
    REQUIRE (lines.size() == 2);
    CHECK (lines[0].first == "THRESHOLD L");
    CHECK (lines[0].second == Catch::Approx (heightOf (-30.0f)).margin (0.05));
    CHECK (lines[1].first == "THRESHOLD R");
    CHECK (lines[1].second == Catch::Approx (heightOf (-12.0f)).margin (0.05));
    unit.set ("channelMode", 4.0f);
    unit.panel.updateDisplays();
    CHECK (view.thresholdLines()[1].first == "THRESHOLD S");
    view.setView (VisualizerPanel::second);
    only (-12.0f);
    view.setView (VisualizerPanel::first);
    only (-30.0f);
}

TEST_CASE ("The threshold line is where compression starts", "[foldout][visualizer]")
{
    Unit unit;
    unit.set ("threshold", -20.0f);
    unit.set ("input", 5.0f);
    unit.set ("calibration", 3.0f);
    unit.processor.prepareToPlay (48000.0, 512);
    const auto line = unit.processor.getThresholdAtInput (0);
    CHECK (line == Catch::Approx (-28.0f));
    juce::MidiBuffer midi;
    const auto reductionAt = [&] (float db)
    {
        for (int block = 0; block < 150; ++block)
        {
            juce::AudioBuffer<float> buffer (2, 512);
            for (int n = 0; n < 512; ++n)
                for (int ch = 0; ch < 2; ++ch)
                    buffer.setSample (ch, n, juce::Decibels::decibelsToGain (db) * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * 1125.0 * n / 48000.0)));
            unit.processor.processBlock (buffer, midi);
        }
        return unit.processor.getGainReductionDb (0);
    };
    // The workbench's Sidechain gain changes how steeply it compresses, not from where.
    for (const auto gain : { 0.0f, 12.0f, -12.0f })
    {
        unit.processor.getDetectorVoicing().setCurrent ({ 0.0f, gain });
        CHECK (unit.processor.getThresholdAtInput (0) == Catch::Approx (line));
        const auto under = reductionAt (line - 4.0f), over = reductionAt (line + 6.0f);
        CAPTURE (gain, under, over);
        CHECK (under < 0.3f);
        CHECK (over > (gain < 0.0f ? 0.5f : 1.5f));
    }
}

TEST_CASE ("The sidechain trace shows what the detector hears, and crosses the threshold where compression starts", "[foldout][visualizer]")
{
    Unit unit;
    unit.panel.setPanelVisible (FoldOut::visualizer, true);
    auto& view = unit.panel.getVisualizer();
    unit.set ("threshold", -24.0f);
    unit.processor.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    auto phase = 0.0;
    struct Heard { float inputDb, sidechainDb, reductionDb; };
    const auto play = [&] (double hz, float leftDb, float rightDb, std::size_t channel = 0, int blocks = 200)
    {
        for (int block = 0; block < blocks; ++block)
        {
            juce::AudioBuffer<float> buffer (2, 512);
            for (int n = 0; n < 512; ++n, phase += juce::MathConstants<double>::twoPi * hz / 48000.0)
            {
                const auto s = static_cast<float> (std::sin (phase));
                buffer.setSample (0, n, juce::Decibels::decibelsToGain (leftDb) * s);
                buffer.setSample (1, n, juce::Decibels::decibelsToGain (rightDb) * s);
            }
            unit.processor.processBlock (buffer, midi);
        }
        const auto& history = unit.processor.getLevelHistory();
        const auto last = history.read (history.count() - 1);
        return Heard { juce::Decibels::gainToDecibels (last.input[channel]), juce::Decibels::gainToDecibels (last.sidechain[channel]),
            unit.processor.getGainReductionDb (static_cast<int> (channel)) };
    };

    // No filter: the same as the input, whatever Input Level does, and no trace of its own.
    unit.panel.updateDisplays();
    CHECK_FALSE (view.isSidechainShown());
    auto heard = play (1000.0, -20.0f, -20.0f);
    CHECK (heard.sidechainDb == Catch::Approx (heard.inputDb).margin (0.7));
    unit.set ("input", 8.0f);
    heard = play (1000.0, -20.0f, -20.0f);
    CHECK (heard.sidechainDb == Catch::Approx (-20.0f).margin (0.7));
    unit.set ("input", 0.0f);

    // A 60 Hz tone well over the threshold, but not once HP 120 has taken it down 12 dB.
    unit.processor.setSidechainFilter (0, 2);
    unit.processor.setSidechainFilter (1, 2);
    unit.panel.updateDisplays();
    CHECK (view.isSidechainShown());
    const auto line = unit.processor.getThresholdAtInput (0);
    heard = play (60.0, line + 8.0f, line + 8.0f, 0, 400);
    CHECK (heard.inputDb > line + 7.0f);
    CHECK (heard.sidechainDb == Catch::Approx (line + 8.0f - 12.3f).margin (0.8));
    CHECK (heard.reductionDb < 0.3f);
    heard = play (60.0, line + 18.3f, line + 18.3f, 0, 400);
    CHECK (heard.sidechainDb == Catch::Approx (line + 6.0f).margin (0.8));
    CHECK (heard.reductionDb > 1.5f);

    // USER, and only for the channel that has it.
    unit.set (CompressorParameters::controlLinkId, 0.0f);
    unit.set (SidechainEq::parameterId (0, 7, SidechainEq::on), 1.0f);
    unit.set (SidechainEq::parameterId (0, 7, SidechainEq::frequency), 200.0f);
    unit.processor.setSidechainFilter (0, 0);
    unit.processor.setSidechainFilter (1, SidechainEq::userMode);
    CHECK (play (5000.0, -10.0f, -10.0f, 1).sidechainDb < -50.0f);
    CHECK (play (5000.0, -10.0f, -10.0f, 0).sidechainDb == Catch::Approx (-10.0f).margin (0.7));
    view.setView (VisualizerPanel::first);
    unit.panel.updateDisplays();
    CHECK_FALSE (view.isSidechainShown());
    view.setView (VisualizerPanel::second);
    unit.panel.updateDisplays();
    CHECK (view.isSidechainShown());

    // Linking the controls puts L's filter on both at once, whatever R's own is set to.
    unit.set ("scUser2", 0.0f);
    unit.set (CompressorParameters::scFilterId, 2.0f);
    unit.set (CompressorParameters::scFilter2Id, 0.0f);
    unit.panel.updateDisplays();
    CHECK_FALSE (view.isSidechainShown());
    unit.set (CompressorParameters::controlLinkId, 1.0f);
    REQUIRE (unit.processor.readParameters().second.scFilterMode == 2);
    REQUIRE (unit.processor.getSidechainFilter (1) == 0);
    unit.panel.updateDisplays();
    CHECK (view.isSidechainShown());
}

TEST_CASE ("The visualizer draws the same scrolled along as all at once", "[foldout][visualizer]")
{
    Unit unit;
    unit.set ("threshold", -18.0f); // So the reduction moves too.
    unit.panel.setPanelVisible (FoldOut::visualizer, true);
    unit.processor.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    juce::Random random (9);
    auto& view = unit.panel.getVisualizer();
    unit.processor.setSidechainFilter (0, 3); // Its trace too.
    unit.panel.updateDisplays();
    view.setView (VisualizerPanel::first);
    juce::Image image (juce::Image::ARGB, 1320, 164, true, juce::SoftwareImageType());
    const auto draw = [&] (juce::Component& c)
    {
        juce::Graphics g (image);
        c.paintEntireComponent (g, false);
        return image.createCopy();
    };
    // Longer than the view, so the strip goes round.
    const auto moments = static_cast<int> (unit.processor.getLevelHistory().length * 1.3);
    juce::AudioBuffer<float> buffer (2, 1264);
    auto scrolled = 0.0;
    auto paints = 0;
    for (int i = 0; i < moments; ++i)
    {
        const auto level = random.nextFloat();
        for (int ch = 0; ch < 2; ++ch)
            for (int n = 0; n < buffer.getNumSamples(); ++n) buffer.setSample (ch, n, level * static_cast<float> (std::sin (0.1 * n)));
        unit.processor.processBlock (buffer, midi);
        if (i % 20 == 0)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            draw (view);
            scrolled += juce::Time::getMillisecondCounterHiRes() - start;
            ++paints;
        }
    }
    const auto running = draw (view);
    view.setView (VisualizerPanel::second); // Draws it all again.
    view.setView (VisualizerPanel::first);
    const auto fresh = draw (view);
    auto different = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
        {
            const auto a = running.getPixelAt (x, y), b = fresh.getPixelAt (x, y);
            const auto off = std::max ({ std::abs (a.getRed() - b.getRed()), std::abs (a.getGreen() - b.getGreen()), std::abs (a.getBlue() - b.getBlue()) });
            different += off > 24 ? 1 : 0;
        }
    // Only the anti-aliasing of a joint here and there may differ, in 105,000 pixels.
    CHECK (different < 60);
    WARN ("Visualizer paint, 20 new columns: " << scrolled / paints << " ms");
}
