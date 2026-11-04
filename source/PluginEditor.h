#pragma once

#include "FrontPanel.h"
#include "GainReductionMeter.h"
#include "StereoLevelMeter.h"
#include "PluginProcessor.h"
#include "TransformerVoicingPanel.h"

class PluginEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    // Dev adds the workbench and the All parameters view; Product is only the finished GUI.
    enum class Edition { dev, product };
    static constexpr auto builtEdition = LUMIERE_PRODUCT_EDITION ? Edition::product : Edition::dev;

    explicit PluginEditor (PluginProcessor& processorToUse, Edition edition = builtEdition);
    ~PluginEditor() override;

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    void timerCallback() override;
    void addDevTools();

    PluginProcessor& processorRef;
    const bool devTools;
    FrontPanel frontPanel;
    // Every parameter, including those with no front-panel art yet.
    juce::GenericAudioProcessorEditor parameterEditor;
    juce::TextButton allParameters { "All parameters" };
    // One gain-reduction meter per channel: Left/Right, or Mid/Side in M/S.
    GainReductionMeter meter, meter2;
    juce::AudioParameterChoice* channelMode = nullptr;
    void updateMeters();
    StereoLevelMeter inputMeter { "IN" }, outputMeter { "OUT" };
    // Which stage the workbench shows: VTB9046 input, VTB1148 output or the 12BH7 output tube.
    enum class Stage { input, output, tube, gainTube, detector, unit, air };
    void showStage (Stage);
    void updateStageVisibility (bool show);
    bool voicingVisible() const noexcept
    {
        return voicingPanel.isVisible() || inputVoicingPanel.isVisible() || tubeVoicingPanel.isVisible() || gainTubeVoicingPanel.isVisible()
            || detectorVoicingPanel.isVisible() || unitVoicingPanel.isVisible() || airVoicingPanel.isVisible();
    }
    TransformerVoicingPanel voicingPanel, inputVoicingPanel;
    TubeVoicingPanel tubeVoicingPanel;
    GainTubeVoicingPanel gainTubeVoicingPanel;
    DetectorVoicingPanel detectorVoicingPanel;
    UnitVoicingPanel unitVoicingPanel;
    AirVoicingPanel airVoicingPanel;
    juce::TextButton voicingToggle { "Hide voicing" };
    juce::TextButton inputStage { "Input xfmr" }, outputStage { "Output xfmr" }, tubeStage { "Output tube" }, gainTubeStage { "Gain tube" },
        detectorStage { "Detector" }, unitStage { "Unit" }, airStage { "Air tube" };
    Stage shownStage = Stage::output;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
