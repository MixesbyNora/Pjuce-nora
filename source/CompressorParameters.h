#pragma once

#include "SidechainEq.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace CompressorParameters
{
struct Specification
{
    const char* id;
    const char* name;
    const char* unit;
    float minimum;
    float maximum;
    float defaultValue;
    float step;
};

// Edit parameter ranges, defaults, and resolution here. The attack-coefficient
// table uses these same bounds and steps, so it stays in sync with automation.
inline constexpr Specification input { "input", "Input", "dB", -12.0f, 12.0f, 0.0f, 0.01f };
// 0 dB is the dial's 0: no compression until it is turned up (owner, 2026-12-27; -18 before).
inline constexpr Specification threshold { "threshold", "Threshold", "dB", -40.0f, 0.0f, 0.0f, 0.01f };
inline constexpr Specification attack { "attack", "Attack", "ms", 0.2f, 30.0f, 5.0f, 0.1f };
inline constexpr Specification release { "release", "Release", "ms", 50.0f, 2000.0f, 200.0f, 1.0f };
inline constexpr Specification makeup { "makeup", "Makeup", "dB", 0.0f, 24.0f, 0.0f, 0.01f };
inline constexpr std::array specifications { input, threshold, attack, release, makeup };
// Appended to the host layout separately to preserve all existing parameter indices.
// Default FB (0) since the analog detector (owner decision 2026-10-24,
// docs/Detector.md): a vari-mu loop is feedback; FF over-compresses with the 12AL5.
inline constexpr Specification fbff { "fbff", "FB/FF", "", 0.0f, 100.0f, 0.0f, 0.1f };
// Level into the detector only (docs/GainTube.md); appended with version hint 8.
inline constexpr Specification calibration { "calibration", "Calibration", "dB", -24.0f, 24.0f, 0.0f, 0.1f };
inline constexpr double fbffSmoothingSeconds = 0.02;

// Program-dependent release: from fullSpeedGrDb of reduction, Release Mod at 100%
// speeds release from the Release time down to fastestReleaseMs (owner decision,
// 2026-10-24: never faster, so the gain cannot follow the waveform; docs/Overdrive.md).
inline constexpr float fullSpeedGrDb = 12.0f;
inline constexpr double fastestReleaseMs = 20.0;
inline constexpr Specification releaseMod { "releaseMod", "Release Mod", "%", 0.0f, 100.0f, 50.0f, 0.1f };
inline constexpr const char* scFilterId = "scFilter";

// Channel mode (owner decision 2026-10-24, docs/ChannelMode.md): L/R or M/S, each
// Linked, Unlinked or Variable (Stereo Link sets how much one channel's detector
// reaches the other). Channel 2 (Right, or Side in M/S) has its own compressor
// controls: the same ranges with "2" ids, appended with version hint 12.
inline constexpr Specification input2 { "input2", "Input 2", "dB", -12.0f, 12.0f, 0.0f, 0.01f };
inline constexpr Specification threshold2 { "threshold2", "Threshold 2", "dB", -40.0f, 0.0f, 0.0f, 0.01f };
inline constexpr Specification attack2 { "attack2", "Attack 2", "ms", 0.2f, 30.0f, 5.0f, 0.1f };
inline constexpr Specification release2 { "release2", "Release 2", "ms", 50.0f, 2000.0f, 200.0f, 1.0f };
inline constexpr Specification makeup2 { "makeup2", "Makeup 2", "dB", 0.0f, 24.0f, 0.0f, 0.01f };
inline constexpr Specification fbff2 { "fbff2", "FB/FF 2", "", 0.0f, 100.0f, 0.0f, 0.1f };
inline constexpr const char* scFilter2Id = "scFilter2";
// Calibration became per channel (owner decision 2026-11-07, the panel's silver
// trim beside each Input Level); channel 2's is appended with version hint 14.
inline constexpr Specification calibration2 { "calibration2", "Calibration 2", "dB", -24.0f, 24.0f, 0.0f, 0.1f };
// DC Threshold (owner decisions 2026-12-29, docs/DcThreshold.md): the sidechain's bias, as on
// the UnFairchild, one trim per channel above Calibration. 5 is the sound without it. Turned
// down, the knee is softer, the ratio lower and Threshold more sensitive; turned up, the
// opposite. Appended with version hint 18.
inline constexpr Specification dcThreshold { "dcThreshold", "DC Threshold", "", 0.0f, 10.0f, 5.0f, 0.1f };
inline constexpr Specification dcThreshold2 { "dcThreshold2", "DC Threshold 2", "", 0.0f, 10.0f, 5.0f, 0.1f };
// Channel 1's control and channel 2's, pair by pair (the control link moves them together).
inline constexpr std::array<std::pair<const char*, const char*>, 10> channelPairs { {
    { "input", "input2" }, { "threshold", "threshold2" }, { "attack", "attack2" }, { "release", "release2" },
    { "makeup", "makeup2" }, { "scFilter", "scFilter2" }, { "fbff", "fbff2" }, { "calibration", "calibration2" },
    { SidechainEq::userIds[0], SidechainEq::userIds[1] }, { "dcThreshold", "dcThreshold2" } } };
inline constexpr const char* channelModeId = "channelMode";
inline constexpr std::array channelModes { "L/R Linked", "L/R Unlinked", "L/R Variable", "M/S Linked", "M/S Unlinked", "M/S Variable" };
inline constexpr Specification stereoLink { "stereoLink", "Stereo Link", "%", 0.0f, 100.0f, 100.0f, 0.1f };
inline constexpr const char* controlLinkId = "controlLink";
// Each channel's own compression switch, the panel's OFF beside its VU meter (owner
// decision 2026-11-07, docs/ChannelMode.md). On the panel, a click moves
// both while Control Link is on (owner decision 2026-12-29); the parameters themselves are not
// linked, so sessions and automation with Mid or Side compressed alone stay as they are. Comp Mix blends the compressor with its own clean input.
// Appended with version hint 15.
inline constexpr std::array<std::pair<const char*, const char*>, 2> compressionOff { {
    { "compOff", "Compression" }, { "compOff2", "Compression 2" } } };
inline constexpr Specification compMix { "compMix", "Comp Mix", "%", 0.0f, 100.0f, 100.0f, 0.1f };
inline constexpr bool isMidSide (int mode) noexcept { return mode >= 3; }
// How much each channel's detector follows the louder one: Linked 1, Unlinked 0,
// Variable the Stereo Link amount.
inline double linkAmount (int mode, float stereoLinkPercent) noexcept
{
    switch (mode % 3)
    {
        case 0: return 1.0;
        case 1: return 0.0;
        default: return std::clamp (static_cast<double> (stereoLinkPercent) * 0.01, 0.0, 1.0);
    }
}

// What a DC Threshold setting does to the detector: nothing at all at 5.
struct SidechainBias
{
    double thresholdShiftDb = 0.0, gainDb = 0.0; // 12AL5: on Threshold's level and the sidechain amplifier.
    float ratio = 4.0f, kneeDb = 6.0f;           // Digital law.
};
inline SidechainBias sidechainBias (float dial) noexcept
{
    // The delay bias in volts sets the 12AL5's knee and ratio; the gain in front of it keeps
    // Threshold from moving as far as the bias does. It must still move enough that turning
    // down always compresses more: at 6 dB the softer ratio undid that below 2.5. Ranges
    // picked by measurement, for the owner to tune by ear.
    constexpr auto biasRangeDb = 12.0, thresholdRangeDb = 9.0;
    const auto turn = std::clamp ((static_cast<double> (dial) - 5.0) / 5.0, -1.0, 1.0);
    return { thresholdRangeDb * turn, (biasRangeDb - thresholdRangeDb) * turn,
        static_cast<float> (4.0 * std::pow (2.0, turn)), static_cast<float> (6.0 * std::pow (0.4, turn)) };
}

constexpr std::size_t stepCount (const Specification& spec) noexcept
{
    return static_cast<std::size_t> ((spec.maximum - spec.minimum) / spec.step + 0.5f) + 1;
}

struct Values
{
    float inputDb = input.defaultValue;
    float thresholdDb = threshold.defaultValue;
    float attackMs = attack.defaultValue;
    float releaseMs = release.defaultValue;
    float makeupDb = makeup.defaultValue;
    int scFilterMode = 0; // SidechainFilterSettings' modes, then SidechainEq::userMode.
    float fbffPercent = fbff.defaultValue;
    float calibrationDb = calibration.defaultValue;
    float releaseModPercent = releaseMod.defaultValue;
    float dcThreshold = CompressorParameters::dcThreshold.defaultValue;
    // One channel's own controls. The fields above are channel 1's; channel 2 follows
    // them unless secondIndependent (so code that sets only those gets two
    // identical channels).
    struct ChannelControls
    {
        float inputDb = input.defaultValue, thresholdDb = threshold.defaultValue, attackMs = attack.defaultValue,
              releaseMs = release.defaultValue, makeupDb = makeup.defaultValue;
        int scFilterMode = 0;
        float fbffPercent = fbff.defaultValue;
        float calibrationDb = calibration.defaultValue;
        float dcThreshold = CompressorParameters::dcThreshold.defaultValue;
    };
    bool secondIndependent = false;
    ChannelControls second {};
    int channelMode = 0;
    float stereoLinkPercent = stereoLink.defaultValue;
    std::array<bool, 2> off {}; // Each channel's compression switched off.
    float mixPercent = compMix.defaultValue;
    std::array<SidechainEq::Settings, 2> eq { SidechainEq::defaults, SidechainEq::defaults }; // Each channel's, used in the USER mode.
    ChannelControls controls (int channel) const noexcept
    {
        if (channel > 0 && secondIndependent) return second;
        return { inputDb, thresholdDb, attackMs, releaseMs, makeupDb, scFilterMode, fbffPercent, calibrationDb, dcThreshold };
    }
};
}
