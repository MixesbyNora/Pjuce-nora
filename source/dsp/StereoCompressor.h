#pragma once

#include "DbGainEnvelope.h"
#include "SoftKneeGainComputer.h"
#include "SidechainEqFilter.h"
#include "GainTube.h"
#include "AmpTube.h"
#include "AnalogDetector.h"
#include "UnitTolerance.h"
#include "Saturation.h"

class StereoCompressor
{
public:
    void prepare (double sampleRate, const CompressorParameters::Values& values) noexcept;
    void setParameters (const CompressorParameters::Values& values) noexcept;
    // Returns the block's maximum reduction for metering; it does not feed back into DSP.
    float process (juce::AudioBuffer<float>& buffer, int numInputChannels) noexcept;
    // The vari-mu gain element (docs/GainTube.md) and the 5751 amplifier after
    // Makeup (docs/TubeStage.md). Off (the default) is the exact digital gain; a
    // change crossfades over 20 ms from the previous element.
    struct GainElement
    {
        bool tube = false;
        GainTube::Settings settings;
        bool amp = false; // Makeup drives it: the amplifier follows the makeup gain.
        // Each channel's own parts (docs/ChannelMismatch.md); nominal by default. The
        // detector reads each channel's sidechain drive from here too.
        std::array<UnitTolerance::Channel, 2> channels {};
        bool operator== (const GainElement& other) const noexcept
        {
            return tube == other.tube && amp == other.amp && settings.tube == other.settings.tube
                && std::abs (settings.gridLevelDb - other.settings.gridLevelDb) < 1.0e-9 && std::abs (settings.imbalance - other.settings.imbalance) < 1.0e-12
                && UnitTolerance::same (channels[0], other.channels[0]) && UnitTolerance::same (channels[1], other.channels[1]);
        }
    };
    void setGainElement (GainElement) noexcept;
    // Headroom's extra drive into both tubes, level-compensated (docs/Overdrive.md).
    // It ramps over 20 ms like Makeup, so automating it is smooth; it is not part
    // of the element, whose changes crossfade.
    void setHeadroomDriveDb (double driveDb, bool immediately = false) noexcept;
    // Tube Drive's share for the 5751 alone, on top of Headroom's; ramped the same way.
    void setAmpDriveDb (double driveDb, bool immediately = false) noexcept;
    // The detector (docs/Detector.md): the 12AL5 analog sidechain, whose control
    // voltage biases the gain tube, or the Digital law (fixed 4:1, 6 dB knee, dB
    // envelope). Digital here by default; the plugin's default voicing is analog.
    // A switch carries the present gain reduction across.
    struct Detector
    {
        bool analog = false;
        double sidechainGainDb = 0.0;
    };
    void setDetector (Detector) noexcept;
    // Carry another compressor's present gain reduction on, at any sample rate.
    void continueFrom (const StereoCompressor& other) noexcept;

    // The larger of the two channels' present gain reduction, or one channel's, as
    // applied to the audio (0 while that channel's compression is off).
    float getGainReductionDb() const noexcept { return std::max (applied[0], applied[1]); }
    float getGainReductionDb (int channel) const noexcept { return applied[static_cast<std::size_t> (channel)]; }
    // Each channel's largest reduction in the last processed block (its meter).
    float getBlockPeakDb (int channel) const noexcept { return blockPeaks[static_cast<std::size_t> (channel)]; }
    // The highest level each detector heard over the last block, after the sidechain filter
    // and as it would be without Input Level: on the same scale as the unit's input.
    float getBlockSidechainPeak (int channel) const noexcept { return sidechainPeaks[static_cast<std::size_t> (channel)]; }

    // The most a channel's gain tubes and 5751 distorted since this was last asked, in
    // percent: the gain tubes' share as Comp Mix lets it through.
    struct Distortion
    {
        double gainTube = 0, amplifier = 0;
    };
    Distortion takeDistortion (int channel) noexcept
    {
        auto& w = working[static_cast<std::size_t> (channel)];
        return { std::exchange (w.gainTube, 0.0), Saturation::amplifier (std::exchange (w.amplifier, 0.0)) };
    }

private:
    struct Element
    {
        GainElement settings;
        std::array<GainTube::Cell, 2> cells;
        std::array<AmpTube::Grid, 2> grids;
        void configure (GainElement, double sampleRate) noexcept;
        // `clean` is the compressor's input before Input Level, which Comp Mix blends
        // in ahead of the 5751. The gain cell has no memory, so the two stay aligned.
        double render (std::size_t channel, double x, double reductionDb, double digitalGain, double makeupGain, double headroomGain, double ampGain, double clean, double mix, Distortion* work) noexcept
        {
            auto y = settings.tube ? cells[channel].process (x, reductionDb, headroomGain) * makeupGain : x * digitalGain;
            if (settings.tube && work != nullptr) work->gainTube = std::max (work->gainTube,
                Saturation::share (mix, std::abs (x) * digitalGain, std::abs (clean)) * cells[channel].distortion (x, reductionDb, headroomGain));
            if (mix < 1.0) y = clean + mix * (y - clean);
            const auto drive = headroomGain * ampGain * settings.channels[channel].ampDrive;
            if (! settings.amp) return y;
            const auto grid = grids[channel].process (y, drive);
            if (work != nullptr) work->amplifier = std::max (work->amplifier, std::abs (grid)); // Volts until it is read.
            return AmpTube::stage().outputForGrid (grid) / drive;
        }
    };
    Element active, next;
    std::array<Distortion, 2> working {};
    int untilLook = 0;
    GainElement requested;
    juce::SmoothedValue<float> elementFade;
    bool fading = false;
    double rate = 48000.0;
    std::array<juce::SmoothedValue<float>, 2> calibrationDb;
    // Each channel's own controls and detector (docs/ChannelMode.md): channel 2 is
    // Right, or Side in the M/S modes. `link` is how much each follows the louder.
    std::array<SoftKneeGainComputer, 2> gainComputers;
    std::array<DbGainEnvelope, 2> envelopes;
    AnalogDetector detector;
    std::array<AnalogDetector::Settings, 2> analogSettings;
    double sidechainGainDb = 0.0, link = 1.0;
    std::array<double, 2> biasGainDb {}; // DC Threshold's share of the sidechain gain.
    bool analog = false;
    // `reduction` is what each detector asks for, `applied` what reaches the audio:
    // the same unless that channel's compression is off (engaged 0) or fading.
    std::array<float, 2> reduction {}, applied {}, blockPeaks {}, sidechainPeaks {};
    std::array<juce::SmoothedValue<float>, 2> engaged;
    juce::SmoothedValue<float> compMix;
    std::array<double, 2> analogGain { 1.0, 1.0 };
    std::array<double, 2> calibrationGain { 1.0, 1.0 };
    std::array<std::uint32_t, 2> calibrationBits {}; // Each cached gain's Calibration (0 dB).
    std::array<SidechainFilter, 2> sidechainFilters;
    // The USER sidechain EQ, in place of the fixed filter while that is chosen.
    std::array<SidechainEqFilter, 2> sidechainEqs;
    std::array<bool, 2> userEq {};
    std::array<juce::SmoothedValue<float>, 2> inputDb, makeupDb, feedbackAmount;
    juce::SmoothedValue<double> headroomDriveDb, ampDriveDb;
};
