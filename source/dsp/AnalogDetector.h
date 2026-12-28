#pragma once

#include "../modules/TriodeModel.h"
#include <array>

// The vari-mu's analog sidechain (owner decision 2026-10-24, docs/Detector.md):
// a sidechain amplifier drives 12AL5 diodes, full-wave (one per polarity), through
// the attack resistor into a timing network whose voltage biases the gain tubes'
// grids. Ratio and knee emerge from the diodes, the network and the gain tube's
// curve; nothing here is a ratio.
//
//   |sidechain| - delay --- Ra --- 12AL5 --+-- Cf || Rf --+-- Cs || Rs --- ground
//                                          control voltage = Vf + Vs
//
// A series pair (the classic program-dependent release): the diode current charges
// both capacitors. A short hit charges mostly the small Cf, which recovers with
// Rf Cf; sustained compression ends up mostly on Cs, which recovers with Rs Cs =
// Release. Release Mod m is the share of a short hit carried by Cf (Cf = C / m,
// Cs = C / (1 - m), C their series value); Rf Cf = Release / 10, at least 20 ms.
// At m = 0 it is one RC. Every value is inferred (no schematic is published):
// C = 1 uF, and Ra is set so Attack is the 63 % time of a 10 dB step over the
// threshold (bigger hits are caught faster, as a peak detector does).
// Threshold is the diodes' delay bias, Calibration the sidechain amplifier's gain.
//
// Each channel has its own network and controls (docs/ChannelMode.md). The stereo
// link is a resistor between the two control nodes: Linked shorts them (a nearly
// zero resistance), Unlinked opens it, and a Variable link k passes k of one
// channel's control voltage to the other in steady state (R_link = R (1 - k) / k,
// R the networks' DC resistance).
class AnalogDetector
{
public:
    struct Settings
    {
        double thresholdDb = -18.0, attackMs = 5.0, releaseMs = 200.0, releaseMod = 0.5, sidechainGainDb = 0.0;
    };
    void prepare (double sampleRate) noexcept;
    void configure (int channel, const Settings&) noexcept;
    void setLink (double amount) noexcept;
    void reset (double controlVolts = 0.0) noexcept;
    void reset (int channel, double controlVolts) noexcept;
    // Take another detector's capacitor voltages: the release goes on where it was.
    void continueFrom (const AnalogDetector& other) noexcept;
    // One sample: each channel's sidechain signal in full-scale units (filtered and
    // FB/FF-blended), with the sidechain amplifier's extra gain (Calibration).
    // Returns both channels' control voltages (volts below the gain tubes'
    // quiescent bias); a mono signal uses channel 1 alone.
    std::array<double, 2> process (const double* sidechain, int channels, std::array<double, 2> calibrationGain) noexcept;
    double controlVolts (int channel = 0) const noexcept { return networks[static_cast<std::size_t> (channel)].fast + networks[static_cast<std::size_t> (channel)].slow; }
    // Sidechain volts per full-scale unit at 0 dB sidechain gain: matched so the
    // 5670's static curve follows the Digital law's 4:1 near a threshold of -18 dB
    // (owner decision; task detector-match, docs/Detector.md).
    static constexpr double sidechainVolts = 40.0;
    static constexpr double timingFarads = 1.0e-6;
    static constexpr double fastestReleaseMs = 20.0;
    // Ra C per millisecond of Attack, one channel's diodes into its own network
    // (task detector-match).
    static constexpr double attackScale = 2.5;

private:
    struct Network
    {
        double scale = sidechainVolts, delay = 0, attackOhms = 1, dcOhms = 1;
        double fastCharge = 0, slowCharge = 0, fastLeak = 0, slowLeak = 0; // dt / C and dt / (R C) for each part.
        double fast = 0, slow = 0, diode = 0; // Capacitor voltages; the last diode voltage (the next solve's start).
    };
    // This network's diode current and its slope against the control voltage.
    static void conduct (Network&, double sidechain, double& current, double& conductance) noexcept;
    void updateLink() noexcept;
    double dt = 1.0 / 192000.0, link = 1.0, linkSiemens = 0.0;
    std::array<Network, 2> networks;
};
