#include "PluginEditor.h"

PluginEditor::PluginEditor (PluginProcessor& processorToUse, Edition edition)
    : AudioProcessorEditor (processorToUse), processorRef (processorToUse), devTools (edition == Edition::dev), frontPanel (processorToUse), parameterEditor (processorToUse),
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
    addAndMakeVisible (meter);
    addAndMakeVisible (meter2);
    meter.setComponentID ("grMeter1");
    meter2.setComponentID ("grMeter2");
    for (auto* p : processorToUse.getParameters())
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p); choice != nullptr && choice->paramID == CompressorParameters::channelModeId)
            channelMode = choice;
    addAndMakeVisible (inputMeter);
    addAndMakeVisible (outputMeter);
    if (devTools)
        addDevTools();
    setResizable (false, false);
    setSize (devTools ? 1136 : 816, 936);
    updateMeters();
    startTimerHz (30);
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
    addAndMakeVisible (voicingPanel);
    addChildComponent (inputVoicingPanel);
    addChildComponent (tubeVoicingPanel);
    addChildComponent (gainTubeVoicingPanel);
    addChildComponent (detectorVoicingPanel);
    addChildComponent (unitVoicingPanel);
    addChildComponent (airVoicingPanel);
    addAndMakeVisible (voicingToggle);
    addAndMakeVisible (inputStage);
    addAndMakeVisible (outputStage);
    addAndMakeVisible (tubeStage);
    addAndMakeVisible (gainTubeStage);
    addAndMakeVisible (detectorStage);
    addAndMakeVisible (unitStage);
    addAndMakeVisible (airStage);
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
    voicingToggle.onClick = [this]
    {
        const auto show = ! voicingVisible();
        updateStageVisibility (show);
        for (auto* button : { &inputStage, &outputStage, &tubeStage, &gainTubeStage, &detectorStage, &unitStage, &airStage })
            button->setVisible (show);
        voicingToggle.setButtonText (show ? "Hide voicing" : "Show voicing");
        setSize (show ? 1136 : 816, 936);
    };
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
    if (voicingVisible())
    {
        updateStageVisibility (true);
        resized();
    }
}

void PluginEditor::paint (juce::Graphics& graphics)
{
    graphics.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    graphics.setColour (juce::Colours::white);
    graphics.setFont (juce::FontOptions (18.0f));
    graphics.drawText ("Lumiere", 16, 12, 432, 28, juce::Justification::centredLeft);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    auto bottom = area.removeFromBottom (160);
    inputMeter.setBounds (bottom.removeFromTop (78));
    bottom.removeFromTop (4);
    outputMeter.setBounds (bottom);
    area.removeFromBottom (16);
    if (voicingVisible())
    {
        auto panel = area.removeFromRight (300);
        panel.removeFromTop (32);
        // Signal-path parts in order, then the control side and the unit, in rows of three.
        const std::array<juce::Button*, 7> order { &inputStage, &gainTubeStage, &airStage, &tubeStage, &outputStage, &detectorStage, &unitStage };
        for (std::size_t i = 0; i < order.size(); i += 3)
        {
            auto stages = panel.removeFromTop (24);
            const auto third = stages.getWidth() / 3;
            for (std::size_t k = i; k < std::min (i + 3, order.size()); ++k)
                order[k]->setBounds (stages.removeFromLeft (third).reduced (2, 0));
            panel.removeFromTop (4);
        }
        panel.removeFromTop (6);
        voicingPanel.setBounds (panel);
        inputVoicingPanel.setBounds (panel);
        tubeVoicingPanel.setBounds (panel);
        gainTubeVoicingPanel.setBounds (panel);
        detectorVoicingPanel.setBounds (panel);
        unitVoicingPanel.setBounds (panel);
        airVoicingPanel.setBounds (panel);
        area.removeFromRight (20);
    }
    voicingToggle.setBounds (getWidth() - 316, 18, voicingVisible() ? 300 : 148, 24);
    meter2.setBounds (area.removeFromRight (160));
    area.removeFromRight (16);
    meter.setBounds (area.removeFromRight (160));
    area.removeFromRight (16);
    area.removeFromTop (32);
    parameterEditor.setBounds (area);
    frontPanel.setBounds (area);
    allParameters.setBounds (area.getRight() - 148, 18, 148, 24);
}

void PluginEditor::timerCallback()
{
    if (devTools)
    {
        voicingPanel.refresh();
        inputVoicingPanel.refresh();
        tubeVoicingPanel.refresh();
        gainTubeVoicingPanel.refresh();
        detectorVoicingPanel.refresh();
        unitVoicingPanel.refresh();
        airVoicingPanel.refresh();
    }
    updateMeters();
    const auto peaks = processorRef.readLevelPeaks();
    inputMeter.setLevelsDb (juce::Decibels::gainToDecibels (peaks.inL, -60.0f),
        juce::Decibels::gainToDecibels (peaks.inR, -60.0f));
    outputMeter.setLevelsDb (juce::Decibels::gainToDecibels (peaks.outL, -60.0f),
        juce::Decibels::gainToDecibels (peaks.outR, -60.0f));
}

void PluginEditor::updateMeters()
{
    const auto midSide = channelMode != nullptr && CompressorParameters::isMidSide (channelMode->getIndex());
    meter.setChannelName (midSide ? "Mid" : "Left");
    meter2.setChannelName (midSide ? "Side" : "Right");
    frontPanel.setChannelNames (midSide ? "Mid" : "Left", midSide ? "Side" : "Right");
    meter.setGainReductionDb (processorRef.getGainReductionDb (0));
    meter2.setGainReductionDb (processorRef.getGainReductionDb (1));
}
