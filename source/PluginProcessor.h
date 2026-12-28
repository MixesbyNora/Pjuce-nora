#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SwitchableSignalPath.h"
#include "GainLinkController.h"
#include "ControlLinkController.h"
#include "TransformerVoicingState.h"

class PluginProcessor : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    TransformerVoicingState& getTransformerVoicing() noexcept { return transformerVoicing; }
    TransformerVoicingState& getInputTransformerVoicing() noexcept { return inputTransformerVoicing; }
    TubeVoicingState& getTubeVoicing() noexcept { return tubeVoicing; }
    GainTubeVoicingState& getGainTubeVoicing() noexcept { return gainTubeVoicing; }
    DetectorVoicingState& getDetectorVoicing() noexcept { return detectorVoicing; }
    UnitVoicingState& getUnitVoicing() noexcept { return unitVoicing; }
    AirVoicingState& getAirVoicing() noexcept { return airVoicing; }
    // Workbench feedback JSON for the output (default) or input transformer.
    juce::String exportTransformerVoicing (bool inputStage = false) const;
    // Workbench feedback JSON for the output tube and the gain tube.
    juce::String exportTubeVoicing() const;
    juce::String exportGainTubeVoicing() const;
    juce::String exportDetectorVoicing() const;
    juce::String exportUnitVoicing() const;
    juce::String exportAirVoicing() const;
    // The compressor settings the audio uses now, with channel 2 derived while the
    // control link is on (docs/ChannelMode.md). Lock-free.
    CompressorParameters::Values readParameters() const noexcept;

    // The oversampling menu (OversamplingChoice), saved with the session but not a
    // host parameter: it changes the latency, which hosts cannot automate. Never
    // call it on the audio thread; the sound changes over in about 40 ms.
    int getOversampling() const { return OversamplingChoice::bounded (static_cast<int> (getPanelSetting ("oversampling", 0))); }
    void setOversampling (int choice);

    // Front panel positions that have no parameter yet (DC Threshold,
    // the meter views), saved with the session. Message thread only.
    juce::var getPanelSetting (const juce::Identifier& name, const juce::var& fallback) const;
    void setPanelSetting (const juce::Identifier& name, const juce::var& value);

    // Maximum positive attenuation in the most recent block; safe for UI polling.
    // One channel's reduction (Left/Right, or Mid/Side in the M/S modes).
    float getGainReductionDb (int channel) const noexcept
    {
        return channelGainReductionDb[static_cast<std::size_t> (channel)].load (std::memory_order_relaxed);
    }
    float getGainReductionDb() const noexcept
    {
        return currentGainReductionDb.load (std::memory_order_relaxed);
    }

    // Single UI consumer: each channel resets atomically after returning its peak.
    LevelMeterPeaks::Readings readLevelPeaks() noexcept
    {
        auto readings = levelPeaks.read();
        if (getTotalNumInputChannels() == 1)
        {
            readings.inR = readings.inL;
            readings.outR = readings.outL;
        }
        return readings;
    }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    BaParameters::Values readBaParameters() const noexcept;
    void applyOversampling();
    void processAudio (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool forceBypass);

    juce::AudioProcessorValueTreeState parameters;
    const std::atomic<float>* input = nullptr;
    const std::atomic<float>* threshold = nullptr;
    const std::atomic<float>* attack = nullptr;
    const std::atomic<float>* release = nullptr;
    const std::atomic<float>* makeup = nullptr;
    const std::atomic<float>* scFilter = nullptr;
    const std::atomic<float>* fbff = nullptr;
    const std::atomic<float>* baBypass = nullptr;
    const std::atomic<float>* baIn = nullptr;
    const std::atomic<float>* baOut = nullptr;
    const std::atomic<float>* baLfm = nullptr;
    const std::atomic<float>* baMix = nullptr;
    const std::atomic<float>* baMonitor = nullptr;
    const std::atomic<float>* xfrmOut = nullptr;
    const std::atomic<float>* xfrmAmount = nullptr;
    const std::atomic<float>* inputXfrmOut = nullptr;
    const std::atomic<float>* outputTubeOut = nullptr;
    const std::atomic<float>* tubeAmount = nullptr;
    const std::atomic<float>* calibration = nullptr;
    const std::atomic<float>* gainTubeOut = nullptr;
    const std::atomic<float>* ampTubeOut = nullptr;
    const std::atomic<float>* releaseMod = nullptr;
    const std::atomic<float>* headroom = nullptr;
    const std::atomic<float>* input2 = nullptr;
    const std::atomic<float>* threshold2 = nullptr;
    const std::atomic<float>* attack2 = nullptr;
    const std::atomic<float>* release2 = nullptr;
    const std::atomic<float>* makeup2 = nullptr;
    const std::atomic<float>* scFilter2 = nullptr;
    const std::atomic<float>* fbff2 = nullptr;
    const std::atomic<float>* calibration2 = nullptr;
    const std::atomic<float>* channelMode = nullptr;
    const std::atomic<float>* stereoLink = nullptr;
    const std::atomic<float>* controlLinked = nullptr;
    const std::atomic<float>* air = nullptr;
    std::array<const std::atomic<float>*, 2> compOff {};
    const std::atomic<float>* compMix = nullptr;
    const std::atomic<float>* tubeDrive = nullptr;
    const std::atomic<float>* xfrmDrive = nullptr;
    SwitchableSignalPath signalPath;
    std::unique_ptr<GainLinkController> gainLink;
    std::unique_ptr<ControlLinkController> controlLink;
    std::atomic<float> currentGainReductionDb { 0.0f };
    std::array<std::atomic<float>, 2> channelGainReductionDb {};
    LevelMeterPeaks levelPeaks;
    TransformerVoicingState transformerVoicing, inputTransformerVoicing;
    TubeVoicingState tubeVoicing;
    GainTubeVoicingState gainTubeVoicing;
    DetectorVoicingState detectorVoicing;
    UnitVoicingState unitVoicing;
    AirVoicingState airVoicing;
    juce::String exportWorkbench (juce::String json, const char* field, const char* stage) const;

    static_assert (std::atomic<float>::is_always_lock_free);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
