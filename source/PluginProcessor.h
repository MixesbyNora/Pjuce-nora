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

    // The Compression Visualizer's last 30 seconds.
    const LevelHistory& getLevelHistory() const noexcept { return levelHistory; }

    // Where a channel starts to compress, on the visualizer's input scale: Threshold, less
    // what Input Level and Calibration add on the way to the detector (dBFS). The workbench's
    // Sidechain gain moves the diodes' bias along with the signal, so it isn't in it.
    float getThresholdAtInput (int channel) const noexcept;

    // The USER sidechain EQ's link, from the panel: `shown` is the channel on screen.
    // Linked, channel 1's EQ serves both, so linking first gives it the one on screen,
    // and unlinking leaves both channels with it. Message thread.
    void setSidechainEqLinked (bool linked, int shown);
    // A channel's Filter position: the seven fixed ones, then USER.
    int getSidechainFilter (int channel) const noexcept;
    void setSidechainFilter (int channel, int position);
    // Held around a drag of the Filter knob, as one gesture for the host.
    void holdSidechainFilter (int channel, bool held);
    // One of the host parameters, by its ID.
    juce::RangedAudioParameter& getRangedParameter (const juce::String& id) const;
    // A channel's own EQ settings. Linked, channel 1's serve both.
    SidechainEq::Settings readSidechainEq (std::size_t channel) const noexcept;
    bool isSidechainEqLinked() const noexcept { return scEqLink->load (std::memory_order_relaxed) >= 0.5f; }
    // The rate the detector's filters run at.
    double getDetectorRate() const noexcept;

    // What the front panel shows that is no parameter (the meter views, which
    // panels are open), saved with the session. Message thread only.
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

    // Each channel's deepest reduction since the last read; between two blocks, the latest
    // block's. Single UI consumer.
    std::array<float, 2> readGainReductionDb() noexcept
    {
        const auto deepest = levelPeaks.readReductionDb();
        return { std::max (deepest[0], getGainReductionDb (0)), std::max (deepest[1], getGainReductionDb (1)) };
    }

    // How much each channel's tubes and transformers have distorted at most since the
    // last read, in percent (Left/Right, or Mid/Side in the M/S modes). Single UI consumer.
    std::array<float, 2> readSaturation() noexcept { return levelPeaks.readSaturation(); }
    // Changes with every block, once its levels are there to read.
    std::uint32_t getMeteredBlocks() const noexcept { return levelPeaks.blocks.load (std::memory_order_acquire); }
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
    const std::atomic<float>* dcThreshold = nullptr;
    const std::atomic<float>* dcThreshold2 = nullptr;
    const std::atomic<float>* channelMode = nullptr;
    const std::atomic<float>* stereoLink = nullptr;
    const std::atomic<float>* controlLinked = nullptr;
    const std::atomic<float>* air = nullptr;
    std::array<const std::atomic<float>*, 2> compOff {};
    const std::atomic<float>* compMix = nullptr;
    const std::atomic<float>* tubeDrive = nullptr;
    const std::atomic<float>* xfrmDrive = nullptr;
    std::array<const std::atomic<float>*, 2> scUser {};
    const std::atomic<float>* scEqLink = nullptr;
    std::array<std::array<std::array<const std::atomic<float>*, SidechainEq::fieldIds.size()>, SidechainEq::bandCount>, 2> scEq {};
    std::array<bool, 2> filterHeld {};
    void copySidechainEq (std::size_t from, std::size_t to);
    SwitchableSignalPath signalPath;
    std::unique_ptr<GainLinkController> gainLink;
    std::unique_ptr<ControlLinkController> controlLink;
    std::atomic<float> currentGainReductionDb { 0.0f };
    std::array<std::atomic<float>, 2> channelGainReductionDb {};
    LevelMeterPeaks levelPeaks;
    LevelHistory levelHistory;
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
