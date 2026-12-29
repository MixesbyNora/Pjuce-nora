#pragma once

#include "AnalogDetector.h"
#include "Biquad.h"
#include <juce_audio_basics/juce_audio_basics.h>

// AIR (owner decisions 2026-10-25, docs/Air.md): a split-load bloom stage after the
// 5751, before the output tube. A GE 6BA6 remote-cutoff pentode per channel, with
// a matched reference section held at the rest bias and subtracted (a bridge), so
// at rest the stage adds exactly nothing. The difference current flows into two
// loads:
//   cathode (in phase)  -> an air network (second-order high-pass at Air frequency,
//                          whose out-of-phase leakage below its corner dips the high
//                          mids) and a little low network (first-order low-pass) -> added
//   plate (inverted)    -> a mid band-pass  -> so it subtracts
// A 12AL5 detector on the stage's input (presence-weighted by a first-order
// 1 kHz high-pass) warms the bias on loud material; the pentode's transconductance
// climbs along its remote-cutoff curve and every load's share grows with it: the
// air blooms, the mids dip a little, the lows lift a hair (expansion, emerging
// from one tube and one detector). AIR (0-100 %) is how much of the stage is mixed
// in, as on the owner's original.
//
// The pentode is a current source (plate resistance about 1 MOhm, far above the
// loads). Both sections' quiescent currents are balanced out, so the bias moving
// does not thump; the warmed section's curvature on the signal remains (even
// harmonics). Inferred values: rest bias -8 V (about 300 uS) in the curve's gentle
// upper part, so the bloom grows smoothly from the threshold; full bloom at -1 V
// (about 4 mS), reached about 12 dB over the bloom threshold, and the curve's top
// softly limits it beyond (-0.5 V at most, no grid current); 0.5 V peak on the grid
// per full-scale unit; detector attack 2 ms, release 150 ms. The workbench sets
// each load's share at full bloom in dB (the air and low lifts in their networks'
// pass-bands).
class AirStage
{
public:
    struct Settings
    {
        double airHz = 9000.0, bloomDb = 6.0, midDipDb = 0.3, lowLiftDb = 0.7, thresholdDb = -24.0;
    };
    void prepare (double sampleRate) noexcept;
    // Recomputes the loads and the detector (no allocation: safe on the audio thread).
    void configure (const Settings&) noexcept;
    // AIR in percent, ramped over 20 ms.
    void setMix (double percent, bool immediately = false) noexcept;
    void reset() noexcept;
    // Take another stage's present bloom, at any sample rate. `active` comes along, so
    // that if AIR is off by now the next block returns the stage to rest.
    void continueFrom (const AirStage& other) noexcept
    {
        detector.continueFrom (other.detector);
        active = other.active;
    }
    // In place, at the internal rate. AIR at 0 % leaves the block untouched.
    void process (juce::AudioBuffer<float>& block, int channels) noexcept;
    // This channel's warmed transconductance above rest, relative to full bloom
    // (0 at rest, 1 at full bloom).
    double getBloom (int channel) const noexcept { return bloom[static_cast<std::size_t> (channel)]; }
    // The most this channel's tube distorted since this was last asked, in percent of
    // the signal, as far as AIR lets it through.
    double takeDistortion (int channel) noexcept
    {
        auto& c = channelStates[static_cast<std::size_t> (channel)];
        const auto peak = std::exchange (c.harmonicPeak, 0.0);
        return c.level > 1.0e-6 ? 100.0 * peak / c.level : 0.0;
    }
    static constexpr double restBiasVolts = -8.0, fullBiasVolts = -1.0, gridVoltsPerUnit = 0.5;
    static constexpr double attackMs = 2.0, releaseMs = 150.0, fullBloomOverDb = 12.0, presenceHz = 1000.0;

private:
    struct Channel
    {
        DoubleBiquad::State air, low, mid, harmonics;
        double presenceState = 0, presenceInput = 0;
        double harmonicPeak = 0, level = 0; // The level held as the irons' is.
    };
    double rate = 192000.0, gmFull = 1.0, gmRest = 0.0, airShare = 0, lowShare = 0, midShare = 0, presenceCoefficient = 0, levelDecay = 1;
    DoubleBiquad::Coefficients airFilter, lowFilter, midFilter;
    AnalogDetector detector;
    std::array<Channel, 2> channelStates;
    std::array<double, 2> bloom {};
    juce::SmoothedValue<double> mix;
    bool active = false;
};
