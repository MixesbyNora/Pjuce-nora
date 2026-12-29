#pragma once

#include "StereoCompressor.h"
#include "LowFrequencyMono.h"
#include "MagneticOversampling.h"
#include "VtbOutputTransformer.h"
#include "AirStage.h"
#include "../OversamplingChoice.h"
#include "../LevelHistory.h"
#include "../PeakAccumulator.h"

class BaSignalPath
{
public:
    void prepare (double sampleRate, int maximumBlockSize,
        const CompressorParameters::Values& compressorValues, const BaParameters::Values& values,
        int oversamplingChoice = OversamplingChoice::automatic);
    // Take over from another path mid-audio (an oversampling change): the detectors'
    // present gain reduction, AIR's bloom and the workbench's level matching, so they
    // go on where they were.
    void continueFrom (const BaSignalPath& other) noexcept
    {
        compressor.continueFrom (other.compressor);
        air.continueFrom (other.air);
        inputTransformer.continueFrom (other.inputTransformer);
        outputTransformer.continueFrom (other.outputTransformer);
        // A stage that is out by now resets on its first sample.
        inputWasProcessing = other.inputWasProcessing;
        outputWasProcessing = other.outputWasProcessing;
    }
    float process (juce::AudioBuffer<float>& buffer, int channels,
        const CompressorParameters::Values& compressorValues, const BaParameters::Values& values,
        LevelMeterPeaks* meters = nullptr, LevelHistory* history = nullptr) noexcept;
    int getLatencySamples() const noexcept { return latency; }
    // Each channel's largest gain reduction in the last block (0 when bypassed):
    // Left/Right, or Mid/Side in the M/S modes.
    float getChannelReductionDb (int channel) const noexcept { return channelPeaks[static_cast<std::size_t> (channel)]; }
    int getOversamplingFactor() const noexcept { return factor; }
    // Audio-thread/offline inspection only.
    const VtbTransformerCore& getInputTransformer() const noexcept { return inputTransformer; }
    const VtbTransformerCore& getOutputTransformer() const noexcept { return outputTransformer; }

private:
    // Each channel's peak, or Mid's and Side's as the M/S modes make them.
    static std::array<float, 2> channelLevels (const std::array<float*, 2>& audio, int channels, int samples, bool midSide) noexcept;
    static float crossfade (float dry, float wet, float amount) noexcept;
    static VtbTransformerCore::Tube outputStage (const BaParameters::Values&) noexcept;
    static bool outputEngaged (const BaParameters::Values&) noexcept;
    // Tube Drive's 5751 share (the 12BH7's is in outputStage) and Xfrm Drive, both irons.
    void setDrives (const BaParameters::Values&, bool immediately) noexcept;
    static StereoCompressor::GainElement gainElement (const BaParameters::Values&) noexcept;
    static StereoCompressor::Detector detector (const BaParameters::Values&) noexcept;
    // Both channels' parts for the Unit workbench (docs/ChannelMismatch.md).
    static std::array<UnitTolerance::Channel, 2> unitChannels (const BaParameters::Values&) noexcept;
    void setUnit (const BaParameters::Values&) noexcept;
    static AirStage::Settings airSettings (const BaParameters::Values&) noexcept;
    // Digital IN, then one shared oversampled region (OversamplingChoice): input transformer
    // (VTB9046, Input XFRM) -> Analog Input + compressor -> output stage: 12BH7
    // follower (Output Tube, Tube Amount) and VTB1148 (Output XFRM, Xfrm Amount),
    // solved jointly. Then LF Mono and Digital OUT at the base rate.
    float processAnalog (juce::AudioBuffer<float>& wet, int channels) noexcept;
    // How hard each channel's tubes and irons worked over the block, for the lights.
    void publishSaturation (LevelMeterPeaks*, int channels, bool bypassed) noexcept;
    StereoCompressor compressor;
    AirStage air;
    VtbTransformerCore inputTransformer, outputTransformer;
    juce::dsp::Oversampling<double> filters { 2 };
    juce::AudioBuffer<double> scratch;
    juce::AudioBuffer<float> compressorBlock;
    juce::SmoothedValue<float> outputActive, inputActive;
    // The levels Mix blends while it is below 100 %, for the lights' share of it.
    std::array<double, 2> wetLevel {}, dryLevel {};
    double levelDecay = 1.0;
    // The M/S matrix around the analog region (docs/ChannelMode.md): 0 is L/R, 1 is
    // M/S; in between a rotation, so a mode change crossfades and stays invertible.
    std::array<float, 2> channelPeaks {}, sidechainPeaks {};
    juce::SmoothedValue<double> midSide;
    // Each input sample's matrix angle, so the decoder uses the angle its (delayed)
    // audio was encoded with: exact even during a mode change.
    std::array<double, 512> angleHistory {};
    std::size_t angleWrite = 0;
    static_assert (512 >= MagneticAudio::capacity + MagneticAudio::maximumLatency);
    std::array<float, MagneticAudio::capacity> activity {}, inputActivity {};
    bool outputWasProcessing = false, inputWasProcessing = false;
    int latency = 0, factor = 4;
    LowFrequencyMono lfm;
    juce::AudioBuffer<float> dry;
    MagneticAudio::StereoDelay dryDelay;
    int chunkCapacity = 1;
    juce::SmoothedValue<float> inputGain, outputGain, mix, bypass;
    std::array<juce::SmoothedValue<float>, 4> monitor;
};
