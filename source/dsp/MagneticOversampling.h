#pragma once

#include <juce_dsp/juce_dsp.h>

namespace MagneticAudio
{
inline constexpr int capacity = 256;
inline constexpr int maximumLatency = 144;
inline constexpr double stopbandDb = -120.0;
inline constexpr std::array upWidths { 0.04, 0.08, 0.08, 0.08 };
// Slightly longer down filters make each stage's round-trip group delay an
// integer base-rate sample. No fractional-delay allpass is needed for dry mix.
// Up/down orders: 198/198, 98/102, 98/110, 98/126.
inline constexpr std::array downWidths { 0.04, 0.07731219348552776, 0.07167688671527778, 0.06255435552210459 };
// Live design (owner decision 2026-10-23, docs/OversamplingOptions.md): relaxed
// linear-phase half-band FIRs, -100 dB stopband, flat to 20 kHz at every
// supported rate. Anything that folds back on decimation lands above 20 kHz.
// Down widths are narrowed slightly so each stage's round trip is a whole
// base-rate sample, keeping dry, Mix and Delta sample-exact at every factor.
// Only the first stage depends on the rate: from 88.2 kHz up it is short, since
// 20 kHz is far from Nyquist. The later stages (4x, 8x, 16x) pass everything the
// first lets through, so they are shorter each time (docs/Oversampling.md).
inline constexpr float relaxedStopbandDb = -100.0f;
struct RelaxedStage { float upWidth, downWidth; int latency; };
struct RelaxedDesign
{
    double rate;
    RelaxedStage first; // 2x.
};
inline constexpr std::array relaxedDesigns {
    RelaxedDesign { 44100.0, { 0.046485260770975034f, 0.046485260770975034f, 69 } },
    RelaxedDesign { 48000.0, { 0.083333333333333315f, 0.083333333333333315f, 39 } },
    RelaxedDesign { 88200.0, { 0.27324263038548752f, 0.27324263038548752f, 11 } },
    RelaxedDesign { 96000.0, { 0.29166666666666663f, 0.29166666666666663f, 11 } },
    RelaxedDesign { 176400.0, { 0.27324263038548752f, 0.27324263038548752f, 11 } },
    RelaxedDesign { 192000.0, { 0.29166666666666663f, 0.29166666666666663f, 11 } },
};
inline constexpr std::array laterStages { RelaxedStage { 0.2f, 0.181f, 9 }, RelaxedStage { 0.3f, 0.25f, 3 }, RelaxedStage { 0.35f, 0.42f, 1 } };
inline const RelaxedDesign* relaxedDesignFor (double sampleRate) noexcept
{
    for (const auto& design : relaxedDesigns)
        if (std::abs (design.rate - sampleRate) < 0.5)
            return &design;
    return nullptr;
}
// The original steep design (passband to about 22 kHz, -120 dB); kept for
// non-standard rates and the research harness.
inline void prepareFilters (juce::dsp::Oversampling<double>& filters, int factor)
{
    filters.clearOversamplingStages();
    if (factor == 1)
        filters.addDummyOversamplingStage();
    std::size_t index = 0;
    for (int stage = 1; stage < factor; stage *= 2, ++index)
        filters.addOversamplingStage (juce::dsp::Oversampling<double>::filterHalfBandFIREquiripple,
            static_cast<float> (upWidths[index]), static_cast<float> (stopbandDb),
            static_cast<float> (downWidths[index]), static_cast<float> (stopbandDb));
    filters.setUsingIntegerLatency (false);
    filters.initProcessing (capacity);
}
// Live filters for a sample rate and any factor up to 16: the relaxed design at
// the standard rates, the original design at others. 1x has no filters at all.
inline void prepareLiveFilters (juce::dsp::Oversampling<double>& filters, int factor, double sampleRate)
{
    const auto* design = relaxedDesignFor (sampleRate);
    if (design == nullptr || factor == 1)
    {
        prepareFilters (filters, factor);
        return;
    }
    filters.clearOversamplingStages();
    auto expected = 0;
    std::size_t index = 0;
    for (int stage = 1; stage < factor; stage *= 2, ++index)
    {
        const auto& s = index == 0 ? design->first : laterStages[index - 1];
        expected += s.latency;
        filters.addOversamplingStage (juce::dsp::Oversampling<double>::filterHalfBandFIREquiripple,
            s.upWidth, relaxedStopbandDb, s.downWidth, relaxedStopbandDb);
    }
    filters.setUsingIntegerLatency (false);
    filters.initProcessing (capacity);
    jassert (std::abs (filters.getLatencyInSamples() - expected) < 1.0e-9);
    juce::ignoreUnused (expected);
}

// Exact integer delay, including signed-zero samples; fixed storage, no locks.
class StereoDelay
{
public:
    void prepare (int samples) noexcept { length = samples; position = 0; data = {}; }
    std::array<float, 2> process (float left, float right) noexcept
    {
        if (length == 0) return { left, right };
        const std::array<float, 2> result { data[0][static_cast<std::size_t> (position)], data[1][static_cast<std::size_t> (position)] };
        data[0][static_cast<std::size_t> (position)] = left;
        data[1][static_cast<std::size_t> (position)] = right;
        if (++position == length) position = 0;
        return result;
    }
private:
    std::array<std::array<float, maximumLatency>, 2> data {};
    int length = 0, position = 0;
};
}
