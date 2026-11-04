#include "helpers/test_helpers.h"
#include <AtlasArt.h>
#include <BaParameters.h>
#include <FrontPanel.h>
#include <PluginProcessor.h>
#include <PluginEditor.h>
#include <catch2/catch_test_macros.hpp>

using AtlasArt::Control;

TEST_CASE ("Atlas frames map onto the rendered cells", "[frontpanel]")
{
    CHECK (AtlasArt::frameForProportion (0.0, 129) == 0);
    CHECK (AtlasArt::frameForProportion (0.5, 129) == 64);
    CHECK (AtlasArt::frameForProportion (1.0, 129) == 128);
    CHECK (AtlasArt::frameForProportion (-1.0, 129) == 0);
    CHECK (AtlasArt::frameForProportion (2.0, 129) == 128);

    CHECK (AtlasArt::knobLayout.rows() == 10);
    CHECK (AtlasArt::switchLayout.rows() == 3);
    CHECK (AtlasArt::cellBounds (AtlasArt::knobLayout, 0, 2) == juce::Rectangle<int> (0, 0, 192, 192));
    CHECK (AtlasArt::cellBounds (AtlasArt::knobLayout, 14, 2) == juce::Rectangle<int> (192, 192, 192, 192));
    CHECK (AtlasArt::cellBounds (AtlasArt::knobLayout, 128, 1) == juce::Rectangle<int> (1056, 864, 96, 96));
    CHECK (AtlasArt::cellBounds (AtlasArt::switchLayout, 8, 2) == juce::Rectangle<int> (256, 256, 128, 128));
}

TEST_CASE ("Every embedded atlas matches its layout", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::SharedResourcePointer<AtlasArt::Library> art;
    for (const auto density : { 1, 2 })
    {
        for (const auto control : { Control::mainKnob, Control::secondaryKnob })
        {
            const auto image = art->control (control, density);
            CHECK (image.getWidth() == 13 * 96 * density);
            CHECK (image.getHeight() == 10 * 96 * density);
        }
        CHECK (art->shadow (Control::mainKnob, density).getWidth() == 96 * density);
        CHECK (art->shadow (Control::mainKnob, density).getHeight() == 96 * density);
        CHECK (art->shadow (Control::secondaryKnob, density).getWidth() == 13 * 96 * density);
        for (const auto& image : { art->control (Control::recessedSwitch, density), art->shadow (Control::recessedSwitch, density) })
        {
            CHECK (image.getWidth() == 3 * 64 * density);
            CHECK (image.getHeight() == 3 * 64 * density);
        }
    }
}

TEST_CASE ("The panel keeps the decoded art between paints", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    const auto decoded = []
    {
        juce::SharedResourcePointer<AtlasArt::Library> art;
        return art->control (Control::mainKnob, 1);
    };
    const auto first = decoded();
    CHECK (decoded().getPixelData() == first.getPixelData());
}

TEST_CASE ("Front panel controls drive the parameters", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    FrontPanel panel (processor);
    panel.setBounds (0, 0, 432, 696);

    const auto parameter = [&processor] (const juce::String& id) -> juce::RangedAudioParameter*
    {
        for (auto* p : processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
                return ranged;
        return nullptr;
    };

    SECTION ("everything fits, without overlapping its neighbours")
    {
        REQUIRE (panel.getKnobs().size() == 16);
        REQUIRE (panel.getSwitches().size() == 8);
        for (auto* knob : panel.getKnobs())
        {
            CHECK (panel.getLocalBounds().contains (knob->getBounds()));
            for (auto* other : panel.getKnobs())
                CHECK ((knob == other || ! knob->getBounds().intersects (other->getBounds())));
        }
        for (auto* lever : panel.getSwitches())
        {
            CHECK (panel.getLocalBounds().contains (lever->getBounds()));
            for (auto* other : panel.getSwitches())
                CHECK ((lever == other || ! lever->getBounds().intersects (other->getBounds())));
        }
    }

    SECTION ("a knob follows its parameter across the whole travel")
    {
        auto* threshold = parameter ("threshold");
        REQUIRE (threshold != nullptr);
        AtlasKnob* knob = nullptr;
        for (auto* candidate : panel.getKnobs())
            if (candidate->getTitle() == "Threshold")
            {
                knob = candidate;
                break;
            }
        REQUIRE (knob != nullptr);
        threshold->setValueNotifyingHost (0.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        CHECK (knob->currentFrame() == 0);
        threshold->setValueNotifyingHost (0.5f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        CHECK (knob->currentFrame() == 64);
        CHECK (knob->getTextFromValue (knob->getValue()) == "-20.00 dB");
        threshold->setValueNotifyingHost (1.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        CHECK (knob->currentFrame() == 128);
    }

    SECTION ("a stage switch is up in circuit and down when out")
    {
        auto* out = parameter (BaParameters::xfrmOut.id);
        REQUIRE (out != nullptr);
        AtlasSwitch* lever = nullptr;
        for (auto* candidate : panel.getSwitches())
            if (candidate->getTitle() == "Out Xfrm")
                lever = candidate;
        REQUIRE (lever != nullptr);
        CHECK (lever->restingFrame() == AtlasArt::switchUpFrame);
        CHECK (lever->currentFrame() == AtlasArt::switchUpFrame);
        lever->setToggleState (true, juce::sendNotificationSync);
        CHECK (out->getValue() > 0.5f);
        CHECK (lever->restingFrame() == AtlasArt::switchDownFrame);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        CHECK (lever->currentFrame() == AtlasArt::switchDownFrame);
    }

    SECTION ("a link switch is up when on")
    {
        for (auto* candidate : panel.getSwitches())
            if (candidate->getTitle() == "IO Link")
            {
                CHECK (candidate->restingFrame() == AtlasArt::switchDownFrame);
                candidate->setToggleState (true, juce::sendNotificationSync);
                CHECK (candidate->restingFrame() == AtlasArt::switchUpFrame);
            }
    }
}

TEST_CASE ("Editor shows the front panel, with every parameter one click away", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    FrontPanel* panel = nullptr;
    juce::GenericAudioProcessorEditor* all = nullptr;
    juce::Button* toggle = nullptr;
    for (auto* child : editor->getChildren())
    {
        if (auto* found = dynamic_cast<FrontPanel*> (child))
            panel = found;
        if (auto* found = dynamic_cast<juce::GenericAudioProcessorEditor*> (child))
            all = found;
        if (child->getComponentID() == "allParametersToggle")
            toggle = dynamic_cast<juce::Button*> (child);
    }
    REQUIRE (panel != nullptr);
    REQUIRE (all != nullptr);
    REQUIRE (toggle != nullptr);
    CHECK (panel->isVisible());
    CHECK_FALSE (all->isVisible());
    CHECK (panel->getWidth() == 432);
    CHECK (panel->getHeight() >= 660);
    toggle->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    CHECK_FALSE (panel->isVisible());
    CHECK (all->isVisible());
}

TEST_CASE ("The product editor is only the finished GUI", "[frontpanel]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    PluginEditor editor (processor, PluginEditor::Edition::product);
    CHECK (editor.getWidth() == 816);
    for (auto* id : { "allParametersToggle", "voicingToggle", "voicingStageOutput", "transformerVoicingPanel" })
        CHECK (editor.findChildWithID (id) == nullptr);

    auto panels = 0;
    for (auto* child : editor.getChildren())
    {
        CHECK (dynamic_cast<juce::GenericAudioProcessorEditor*> (child) == nullptr);
        if (auto* panel = dynamic_cast<FrontPanel*> (child); panel != nullptr && panel->isVisible())
            ++panels;
    }
    CHECK (panels == 1);
    CHECK (editor.findChildWithID ("grMeter1") != nullptr);
    CHECK (editor.findChildWithID ("grMeter2") != nullptr);
}
