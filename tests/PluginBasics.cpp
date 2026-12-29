#include "helpers/test_helpers.h"
#include <PluginProcessor.h>
#include <PluginEditor.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

TEST_CASE ("Plugin instance", "[instance]")
{
    PluginProcessor testPlugin;

    SECTION ("name")
    {
        CHECK_THAT (testPlugin.getName().toStdString(),
            Catch::Matchers::Equals ("Lumiere Dev"));
    }

    SECTION ("program name")
    {
        // Steinberg's VST3 validator fails plugins whose programs have no name
        CHECK (testPlugin.getProgramName (0).isNotEmpty());
    }
}

TEST_CASE ("Editor is the front panel, with the generic controls behind it", "[editor]")
{
    PluginProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (dynamic_cast<PluginEditor*> (editor.get()) != nullptr);
    CHECK (editor->isResizable()); // As a whole: WindowSizeTests.cpp.
    CHECK (editor->getWidth() == 1320);
    CHECK (editor->getHeight() == 672 + PluginEditor::devBarHeight);

    juce::GenericAudioProcessorEditor* controls = nullptr;
    FrontPanel* panel = nullptr;
    for (auto* child : editor->getChildren())
    {
        for (auto* inside : child->getChildren())
            if (auto* generic = dynamic_cast<juce::GenericAudioProcessorEditor*> (inside))
                controls = generic;
        if (auto* found = dynamic_cast<FrontPanel*> (child))
            panel = found;
    }
    REQUIRE (controls != nullptr);
    REQUIRE (panel != nullptr);
    CHECK_FALSE (controls->getParentComponent()->isVisible()); // Behind All parameters; the front panel shows first.
    CHECK (panel->isVisible());
    CHECK (editor->getLocalBounds().contains (panel->getBounds()));

    // Optional local snapshot for inspecting the panel without opening an audio device.
    if (const auto* previewPath = std::getenv ("LUMIERE_EDITOR_PREVIEW"))
    {
        // With LUMIERE_PREVIEW_TURN=<knob>=<0 to 1>, as it is being turned: the trims show their value.
        if (const auto* turned = std::getenv ("LUMIERE_PREVIEW_TURN"))
        {
            const auto turn = juce::String::fromUTF8 (turned);
            auto* knob = panel->findKnob (turn.upToFirstOccurrenceOf ("=", false, false));
            REQUIRE (knob != nullptr);
            knob->setValue (turn.fromFirstOccurrenceOf ("=", false, false).getDoubleValue(), juce::sendNotificationSync);
        }
        if (std::getenv ("LUMIERE_PREVIEW_FOLDS") != nullptr)
            for (const auto fold : { FrontPanel::FoldOut::visualizer, FrontPanel::FoldOut::sidechainEq }) panel->setPanelVisible (fold, true);
        if (const auto* size = std::getenv ("LUMIERE_PREVIEW_SCALE")) dynamic_cast<PluginEditor&> (*editor).setWindowScale (juce::String (size).getDoubleValue());
        panel->updateDisplays();
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, std::getenv ("LUMIERE_PREVIEW_SCALE") != nullptr ? 1.0f : 2.0f);
        juce::FileOutputStream output { juce::File (juce::String::fromUTF8 (previewPath)) };
        REQUIRE (output.openedOk());
        REQUIRE (output.setPosition (0));
        REQUIRE (output.truncate().wasOk());
        REQUIRE (juce::PNGImageFormat().writeImageToStream (image, output));
    }
}


#ifdef PAMPLEJUCE_IPP
    #include <ipp.h>

TEST_CASE ("IPP version", "[ipp]")
{
    #if defined(__APPLE__)
        // macOS uses 2021.9.1 from pip wheel (only x86_64 version available)
        CHECK_THAT (ippsGetLibVersion()->Version, Catch::Matchers::Equals ("2021.9.1 (r0x7e208212)"));
    #else
        CHECK_THAT (ippsGetLibVersion()->Version, Catch::Matchers::Equals ("2026.0.0 (r0xa7ad6ebc)"));
    #endif
}
#endif
