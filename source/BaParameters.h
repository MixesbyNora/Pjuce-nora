#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "TransformerVoicing.h"
#include "TubeVoicing.h"
#include "GainTubeVoicing.h"
#include "DetectorVoicing.h"
#include "UnitVoicing.h"
#include "AirVoicing.h"

namespace BaParameters
{
struct FloatSpecification
{
    const char* id;
    const char* name;
    const char* unit;
    float minimum;
    float maximum;
    float step;
    float initial;
    float midpoint = 0.0f;
    float offBelow = 0.0f;
};
struct BoolSpecification
{
    const char* id;
    const char* name;
    bool initial;
};
inline constexpr BoolSpecification bypass { "bypass", "Bypass", false };
inline constexpr FloatSpecification inGain { "inGain", "IN", "dB", -24.0f, 24.0f, 0.1f, 0.0f };
inline constexpr FloatSpecification outGain { "outGain", "OUT", "dB", -24.0f, 24.0f, 0.1f, 0.0f };
inline constexpr BoolSpecification ioLink { "ioLink", "IN/OUT Link", false };
// IDs stay stable for automation; names are what hosts show.
inline constexpr BoolSpecification xfrmOut { "xfrmOut", "Output XFRM", false };
inline constexpr BoolSpecification inputXfrmOut { "inputXfrmOut", "Input XFRM", false };
// The 12BH7 follower driving the output transformer (docs/TubeStage.md).
inline constexpr BoolSpecification outputTubeOut { "outputTubeOut", "Output Tube", false };
// The tube's own drive, mapped like Xfrm Amount.
inline constexpr FloatSpecification tubeAmount { "tubeAmount", "Tube Amount", "%", 0.0f, 100.0f, 0.1f, 400.0f / 7.0f };
// The compressor's vari-mu gain element; Out is the exact digital gain (docs/GainTube.md).
inline constexpr BoolSpecification gainTubeOut { "gainTubeOut", "Gain Tube", false };
// The 5751 amplifier after Makeup (docs/TubeStage.md); Out is a clean gain.
inline constexpr BoolSpecification ampTubeOut { "ampTubeOut", "Amp Tube", false };
// Headroom (owner decision, 2026-10-24; docs/Overdrive.md): the analog reference
// for every saturating stage, both irons and all three tubes, but not the
// compressor law or Calibration. H dB means 0 dBu = -H dBFS (0 dBFS = +H dBu).
// More is cleaner. The stages were calibrated at 18 dB, the default since 2026-12-27
// (owner; 14 before, which drove them all 4 dB harder).
inline constexpr FloatSpecification headroom { "headroom", "Headroom", "dB", 6.0f, 30.0f, 0.1f, 18.0f };
// AIR (owner decisions 2026-10-25, docs/Air.md): how much of the 6BA6 bloom stage is
// mixed in after the 5751; 0 % leaves the audio untouched. Version hint 13.
inline constexpr FloatSpecification air { "air", "AIR", "%", 0.0f, 100.0f, 0.1f, 0.0f };
// Tube Drive and Xfrm Drive (owner decision 2026-12-26, docs/TubeStage.md): how hard
// the 5751 and 12BH7 (never the gain tubes), and both irons, are driven, with the
// level compensated. 50 % is the calibrated drive, exactly the sound without the
// knobs; the ends are driveRangeDb below and above it. They start at 0 %, the cleanest
// (owner, 2026-12-27; 50 % before). Version hint 16.
inline constexpr FloatSpecification tubeDrive { "tubeDrive", "Tube Drive", "%", 0.0f, 100.0f, 0.1f, 0.0f };
inline constexpr FloatSpecification xfrmDrive { "xfrmDrive", "Xfrm Drive", "%", 0.0f, 100.0f, 0.1f, 0.0f };
// Marks a session saved since Threshold, Headroom and the drives got new defaults
// (2026-12-27); without it, what it has no value for takes the earlier ones.
inline constexpr const char* defaultsVersionId = "defaultsVersion";
inline constexpr int defaultsVersion = 2;
inline constexpr double driveRangeDb = 18.0;
inline double stageDriveDb (float percent) noexcept { return (static_cast<double> (percent) - 50.0) / 50.0 * driveRangeDb; }
inline constexpr double calibratedHeadroomDb = 18.0;
// Extra drive every saturating stage gets for a Headroom setting.
inline double headroomDriveDb (float headroomDb) noexcept { return calibratedHeadroomDb - static_cast<double> (headroomDb); }
// Amounts are drive only (-24 to +18 dB; 400/7 % is the calibrated 0 dB, the
// default). Owner decision: the In/Out switches are the only bypass.
inline constexpr FloatSpecification xfrmAmount { "xfrmAmount", "Xfrm Amount", "%", 0.0f, 100.0f, 0.1f, 400.0f / 7.0f };
inline constexpr FloatSpecification lfm { "lfm", "LFM", "Hz", 0.0f, 250.0f, 0.1f, 0.0f, 70.0f, 20.0f };
inline constexpr FloatSpecification mix { "mix", "Mix", "%", 0.0f, 100.0f, 0.1f, 100.0f };
inline constexpr const char* monitorId = "monitor";
inline constexpr const char* monitorName = "Monitor";
inline constexpr std::array monitorChoices { "LR", "M", "S", "D" };
inline constexpr int monitorInitial = 0;
inline constexpr double gainRampSeconds = 0.02;
inline constexpr double lfmRampSeconds = 0.02;
inline constexpr double switchRampSeconds = 0.01;
inline constexpr double lfmQ = 0.7071067811865476;

struct Values
{
    float inGainDb = inGain.initial;
    float outGainDb = outGain.initial;
    float lfmHz = lfm.initial;
    float mixPercent = mix.initial;
    bool bypassed = bypass.initial;
    int monitor = monitorInitial;
    bool transformerOut = xfrmOut.initial;
    float transformerAmountPercent = xfrmAmount.initial;
    TransformerVoicing::Values transformerVoicing;
    bool voicingLevelMatch = false;
    // Input transformer (VTB9046) workbench voicing; the stage is always in circuit.
    TransformerVoicing::Values inputTransformerVoicing;
    bool inputVoicingLevelMatch = false;
    bool inputTransformerOut = inputXfrmOut.initial;
    // Output tube workbench voicing, and its bypass.
    TubeVoicing::Values tubeVoicing;
    bool tubeVoicingLevelMatch = false;
    bool outputTubeOut = BaParameters::outputTubeOut.initial;
    float tubeAmountPercent = tubeAmount.initial;
    GainTubeVoicing::Values gainTubeVoicing;
    bool gainTubeOut = BaParameters::gainTubeOut.initial;
    bool ampTubeOut = BaParameters::ampTubeOut.initial;
    float headroomDb = headroom.initial;
    // Detector workbench (docs/Detector.md): 12AL5 by default.
    DetectorVoicing::Values detectorVoicing;
    // Unit workbench (docs/ChannelMismatch.md): a matched pair by default.
    UnitVoicing::Values unitVoicing;
    // AIR and its Air tube workbench (docs/Air.md).
    float airPercent = air.initial;
    AirVoicing::Values airVoicing;
    float tubeDrivePercent = tubeDrive.initial, transformerDrivePercent = xfrmDrive.initial;
};

void appendLayout (juce::AudioProcessorValueTreeState::ParameterLayout& layout);
}
