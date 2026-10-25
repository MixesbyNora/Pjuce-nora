#pragma once

#include "TransformerVoicingState.h"
#include "TransformerMeasurementView.h"
#include "VoicingPanel.h"

// A transformer workbench: the generic voicing panel plus its measurement tab.
class TransformerVoicingPanel : public VoicingPanel<TransformerVoicing::Schema>
{
public:
    explicit TransformerVoicingPanel (TransformerVoicingState& state, std::function<juce::String()> exportSettings = {},
        juce::String titleText = "Output Transformer Voicing", juce::String componentId = "transformerVoicingPanel",
        ModuleSpike::TransformerParameters calibration = ModuleSpike::vtb1148OutputC(), juce::String stage = "VTB1148 output");

private:
    TransformerMeasurementView measurements;
};
using TubeVoicingPanel = VoicingPanel<TubeVoicing::Schema>;
using GainTubeVoicingPanel = VoicingPanel<GainTubeVoicing::Schema>;
using DetectorVoicingPanel = VoicingPanel<DetectorVoicing::Schema>;
using AirVoicingPanel = VoicingPanel<AirVoicing::Schema>;
// The Unit stage (docs/ChannelMismatch.md), with New unit: another reproducible
// set of parts for the selected slot.
class UnitVoicingPanel : public VoicingPanel<UnitVoicing::Schema>
{
public:
    UnitVoicingPanel (UnitVoicingState& stateToUse, std::function<juce::String()> exportSettings)
        : VoicingPanel<UnitVoicing::Schema> (stateToUse, std::move (exportSettings), "Unit Voicing", "unitVoicingPanel", false), unit (stateToUse)
    {
        newUnit.setComponentID ("voicingNewUnit");
        newUnit.onClick = [this]
        {
            const auto snapshot = unit.read();
            auto values = snapshot.reference ? UnitVoicing::Values {} : snapshot.useB ? snapshot.b : snapshot.a;
            values[UnitVoicing::unitNumber] = static_cast<float> (juce::Random::getSystemRandom().nextInt ({ 1, 1001 }));
            unit.setCurrent (values);
            refresh();
        };
        setExtraButton (newUnit);
    }

private:
    UnitVoicingState& unit;
    juce::TextButton newUnit { "New unit" };
};
