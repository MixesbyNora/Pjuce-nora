#include "PluginEditor.h"

PluginEditor::PluginEditor (PluginProcessor& processorToUse, Edition edition)
    : AudioProcessorEditor (processorToUse), devTools (edition == Edition::dev), frontPanel (processorToUse), parameterEditor (processorToUse),
      voicingPanel (processorToUse.getTransformerVoicing(), [&processorToUse] { return processorToUse.exportTransformerVoicing(); }),
      inputVoicingPanel (processorToUse.getInputTransformerVoicing(), [&processorToUse] { return processorToUse.exportTransformerVoicing (true); },
          "Input Transformer Voicing", "inputTransformerVoicingPanel", ModuleSpike::vtb9046LineInputC(), "VTB9046 line input"),
      tubeVoicingPanel (processorToUse.getTubeVoicing(), [&processorToUse] { return processorToUse.exportTubeVoicing(); },
          "Output Tube Voicing", "tubeVoicingPanel"),
      gainTubeVoicingPanel (processorToUse.getGainTubeVoicing(), [&processorToUse] { return processorToUse.exportGainTubeVoicing(); },
          "Gain Tube Voicing", "gainTubeVoicingPanel", false),
      detectorVoicingPanel (processorToUse.getDetectorVoicing(), [&processorToUse] { return processorToUse.exportDetectorVoicing(); },
          "Detector Voicing", "detectorVoicingPanel", false),
      unitVoicingPanel (processorToUse.getUnitVoicing(), [&processorToUse] { return processorToUse.exportUnitVoicing(); }),
      airVoicingPanel (processorToUse.getAirVoicing(), [&processorToUse] { return processorToUse.exportAirVoicing(); },
          "Air Tube Voicing", "airVoicingPanel", false)
{
    addAndMakeVisible (frontPanel);
    if (devTools)
        addDevTools();
    setResizable (false, false);
    fitToPanel();
    startTimerHz (30);
}

void PluginEditor::fitToPanel()
{
    setSize (frontPanel.getWidth(), frontPanel.getHeight() + (devTools ? devBarHeight : 0));
}

void PluginEditor::childBoundsChanged (juce::Component* child)
{
    if (child == &frontPanel && getHeight() > 0) fitToPanel();
}

void PluginEditor::addDevTools()
{
    parameterEditor.setResizable (false, false);
    addChildComponent (parameterEditor);
    addAndMakeVisible (allParameters);
    allParameters.setComponentID ("allParametersToggle");
    allParameters.onClick = [this]
    {
        const auto showAll = ! parameterEditor.isVisible();
        parameterEditor.setVisible (showAll);
        frontPanel.setVisible (! showAll);
        allParameters.setButtonText (showAll ? "Front panel" : "All parameters");
    };
    addChildComponent (workbenchBackdrop);
    addChildComponent (voicingPanel);
    addChildComponent (inputVoicingPanel);
    addChildComponent (tubeVoicingPanel);
    addChildComponent (gainTubeVoicingPanel);
    addChildComponent (detectorVoicingPanel);
    addChildComponent (unitVoicingPanel);
    addChildComponent (airVoicingPanel);
    addAndMakeVisible (voicingToggle);
    for (auto* button : { &inputStage, &outputStage, &tubeStage, &gainTubeStage, &detectorStage, &unitStage, &airStage })
        addChildComponent (button);
    inputStage.setComponentID ("voicingStageInput");
    outputStage.setComponentID ("voicingStageOutput");
    tubeStage.setComponentID ("voicingStageTube");
    gainTubeStage.setComponentID ("voicingStageGainTube");
    detectorStage.setComponentID ("voicingStageDetector");
    unitStage.setComponentID ("voicingStageUnit");
    airStage.setComponentID ("voicingStageAir");
    for (auto* button : { &inputStage, &outputStage, &tubeStage, &gainTubeStage, &detectorStage, &unitStage, &airStage })
    {
        button->setClickingTogglesState (false);
        button->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff287f9b));
    }
    inputStage.onClick = [this] { showStage (Stage::input); };
    outputStage.onClick = [this] { showStage (Stage::output); };
    tubeStage.onClick = [this] { showStage (Stage::tube); };
    gainTubeStage.onClick = [this] { showStage (Stage::gainTube); };
    detectorStage.onClick = [this] { showStage (Stage::detector); };
    unitStage.onClick = [this] { showStage (Stage::unit); };
    airStage.onClick = [this] { showStage (Stage::air); };
    outputStage.setToggleState (true, juce::dontSendNotification);
    voicingToggle.setComponentID ("voicingToggle");
    voicingToggle.onClick = [this] { showWorkbench (! voicingVisible()); };
}

PluginEditor::~PluginEditor()
{
    stopTimer();
}

void PluginEditor::updateStageVisibility (bool show)
{
    voicingPanel.setVisible (show && shownStage == Stage::output);
    inputVoicingPanel.setVisible (show && shownStage == Stage::input);
    tubeVoicingPanel.setVisible (show && shownStage == Stage::tube);
    gainTubeVoicingPanel.setVisible (show && shownStage == Stage::gainTube);
    detectorVoicingPanel.setVisible (show && shownStage == Stage::detector);
    unitVoicingPanel.setVisible (show && shownStage == Stage::unit);
    airVoicingPanel.setVisible (show && shownStage == Stage::air);
}

void PluginEditor::showWorkbench (bool show)
{
    updateStageVisibility (show);
    for (auto* button : { &inputStage, &outputStage, &tubeStage, &gainTubeStage, &detectorStage, &unitStage, &airStage })
        button->setVisible (show);
    voicingToggle.setButtonText (show ? "Hide voicing" : "Show voicing");
    workbenchBackdrop.setVisible (show);
    resized();
}

void PluginEditor::showStage (Stage stage)
{
    shownStage = stage;
    inputStage.setToggleState (stage == Stage::input, juce::dontSendNotification);
    outputStage.setToggleState (stage == Stage::output, juce::dontSendNotification);
    tubeStage.setToggleState (stage == Stage::tube, juce::dontSendNotification);
    gainTubeStage.setToggleState (stage == Stage::gainTube, juce::dontSendNotification);
    detectorStage.setToggleState (stage == Stage::detector, juce::dontSendNotification);
    unitStage.setToggleState (stage == Stage::unit, juce::dontSendNotification);
    airStage.setToggleState (stage == Stage::air, juce::dontSendNotification);
    showWorkbench (true);
}

void PluginEditor::paint (juce::Graphics& graphics)
{
    graphics.fillAll (juce::Colour (0xff141312));
}

void PluginEditor::resized()
{
    frontPanel.setTopLeftPosition (0, 0);
    parameterEditor.setBounds (frontPanel.getBounds());
    if (! devTools)
        return;

    auto bar = getLocalBounds().removeFromBottom (devBarHeight).reduced (8, 6);
    allParameters.setComponentID ("allParametersToggle");
    allParameters.setBounds (bar.removeFromLeft (140));
    bar.removeFromLeft (8);
    voicingToggle.setBounds (bar.removeFromLeft (120));
    bar.removeFromLeft (16);
    // Signal-path parts in order, then the control side and the unit.
    for (auto* button : { &inputStage, &gainTubeStage, &airStage, &tubeStage, &outputStage, &detectorStage, &unitStage })
    {
        button->setBounds (bar.removeFromLeft (104));
        bar.removeFromLeft (4);
    }

    const auto workbench = frontPanel.getBounds().removeFromRight (workbenchWidth);
    workbenchBackdrop.setBounds (workbench);
    for (auto* panel : std::initializer_list<juce::Component*> { &voicingPanel, &inputVoicingPanel, &tubeVoicingPanel, &gainTubeVoicingPanel,
             &detectorVoicingPanel, &unitVoicingPanel, &airVoicingPanel })
        panel->setBounds (workbench.reduced (10));
}

void PluginEditor::timerCallback()
{
    if (devTools && voicingVisible())
    {
        voicingPanel.refresh();
        inputVoicingPanel.refresh();
        tubeVoicingPanel.refresh();
        gainTubeVoicingPanel.refresh();
        detectorVoicingPanel.refresh();
        unitVoicingPanel.refresh();
        airVoicingPanel.refresh();
    }
}
