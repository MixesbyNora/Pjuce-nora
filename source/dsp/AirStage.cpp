#include "AirStage.h"
#include "Saturation.h"
#include <juce_dsp/juce_dsp.h>

namespace
{
// The 6BA6's plate current and transconductance against grid voltage, tabulated
// (cubic Hermite) once at prepare and shared.
const ModuleSpike::HermiteTable& pentodeTable() noexcept
{
    static const ModuleSpike::HermiteTable table (-45.0, 0.5, 0.002, [] (double vg)
    {
        const auto c = ModuleSpike::pentodeCurrent (ModuleSpike::ge6ba6(), vg);
        return ModuleSpike::HermiteTable::Knot { c.ia, c.dVg };
    });
    return table;
}
ModuleSpike::HermiteTable::Knot pentode (double vg) noexcept
{
    const auto& table = pentodeTable();
    if (table.contains (vg)) return table (vg);
    const auto c = ModuleSpike::pentodeCurrent (ModuleSpike::ge6ba6(), vg);
    return { c.ia, c.dVg };
}
DoubleBiquad::Coefficients biquad (const std::array<double, 6>& raw) noexcept
{
    return { raw[0] / raw[3], raw[1] / raw[3], raw[2] / raw[3], raw[4] / raw[3], raw[5] / raw[3] };
}
}

void AirStage::prepare (double sampleRate) noexcept
{
    rate = sampleRate;
    pentodeTable();
    detector.prepare (sampleRate);
    detector.setLink (0.0);
    gmRest = pentode (restBiasVolts).d;
    gmFull = pentode (fullBiasVolts).d - gmRest;
    presenceCoefficient = std::exp (-2.0 * juce::MathConstants<double>::pi * presenceHz / sampleRate);
    levelDecay = Saturation::levelDecay (sampleRate);
    mix.reset (sampleRate, 0.02);
    configure ({});
    reset();
}

void AirStage::configure (const Settings& s) noexcept
{
    using Factory = juce::dsp::IIR::ArrayCoefficients<double>;
    // The loads: a second-order air high-pass on the cathode, whose leakage below its
    // corner is out of phase, so as the tube warms it also dips the high mids (most
    // near the corner, less lower down); a first-order low network beside it; and the
    // mid band-pass on the plate (fixed at 1.5 kHz, Q 0.7).
    const auto firstOrder = [] (const std::array<double, 4>& raw) -> DoubleBiquad::Coefficients
    {
        return { raw[0] / raw[2], raw[1] / raw[2], 0.0, raw[3] / raw[2], 0.0 };
    };
    airFilter = biquad (Factory::makeHighPass (rate, std::min (s.airHz, 0.45 * rate), 0.7071));
    lowFilter = firstOrder (Factory::makeFirstOrderLowPass (rate, 90.0));
    midFilter = biquad (Factory::makeBandPass (rate, 1500.0, 0.7));
    // Each load's share of the signal at full bloom.
    airShare = std::pow (10.0, s.bloomDb / 20.0) - 1.0;
    lowShare = std::pow (10.0, s.lowLiftDb / 20.0) - 1.0;
    midShare = 1.0 - std::pow (10.0, -s.midDipDb / 20.0);
    // The detector warms the bias from rest to full bloom over fullBloomOverDb above
    // the threshold: its control voltage there is the whole bias range.
    const auto threshold = std::pow (10.0, s.thresholdDb / 20.0);
    const auto range = fullBiasVolts - restBiasVolts;
    const auto scale = range / (threshold * (std::pow (10.0, fullBloomOverDb / 20.0) - 1.0));
    for (int ch = 0; ch < 2; ++ch)
        detector.configure (ch, { s.thresholdDb, attackMs, releaseMs, 0.0, 20.0 * std::log10 (scale / AnalogDetector::sidechainVolts) });
}

void AirStage::setMix (double percent, bool immediately) noexcept
{
    const auto amount = std::clamp (percent * 0.01, 0.0, 1.0);
    if (immediately) mix.setCurrentAndTargetValue (amount);
    else mix.setTargetValue (amount);
}

void AirStage::reset() noexcept
{
    detector.reset();
    channelStates = {};
    bloom = {};
}

void AirStage::process (juce::AudioBuffer<float>& block, int channels) noexcept
{
    channels = std::min ({ channels, block.getNumChannels(), 2 });
    if (! mix.isSmoothing() && ! (mix.getTargetValue() > 0.0))
    {
        // AIR at 0 %: untouched. The stage returns to rest, so AIR coming back in
        // starts from rest.
        mix.skip (block.getNumSamples());
        if (active) reset();
        active = false;
        return;
    }
    active = true;
    auto* const* audio = block.getArrayOfWritePointers();
    for (int n = 0; n < block.getNumSamples(); ++n)
    {
        // The detector hears each channel's input through the presence high-pass.
        std::array<double, 2> sidechain {};
        for (int ch = 0; ch < channels; ++ch)
        {
            auto& c = channelStates[static_cast<std::size_t> (ch)];
            const auto x = static_cast<double> (audio[ch][n]);
            c.presenceState = presenceCoefficient * (c.presenceState + x - c.presenceInput);
            c.presenceInput = x;
            sidechain[static_cast<std::size_t> (ch)] = c.presenceState;
        }
        const auto control = detector.process (sidechain.data(), channels, { 1.0, 1.0 });
        const auto amount = mix.getNextValue();
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto i = static_cast<std::size_t> (ch);
            auto& c = channelStates[i];
            const auto x = static_cast<double> (audio[ch][n]);
            // The warmed bias, never past -0.5 V (no grid current). Each section's signal
            // current with its quiescent current balanced out, the reference section's
            // (at rest) subtracted: zero at rest.
            const auto bias = std::min (restBiasVolts + control[i], -0.5);
            const auto grid = gridVoltsPerUnit * x;
            const auto warm = pentode (bias), rest = pentode (restBiasVolts);
            const auto current = (pentode (bias + grid).f - warm.f) - (pentode (restBiasVolts + grid).f - rest.f);
            bloom[i] = (warm.d - gmRest) / gmFull;
            // In full-scale units: the input itself at full bloom (small signal).
            const auto u = current / (gmFull * gridVoltsPerUnit);
            const auto added = airShare * DoubleBiquad::processSample (u, airFilter, c.air)
                + lowShare * DoubleBiquad::processSample (u, lowFilter, c.low)
                - midShare * DoubleBiquad::processSample (u, midFilter, c.mid);
            // What its curvature alone adds, nearly all of it through the air network.
            const auto bent = (current - (warm.d - rest.d) * grid) / (gmFull * gridVoltsPerUnit);
            c.harmonicPeak = std::max (c.harmonicPeak, std::abs (amount * airShare * DoubleBiquad::processSample (bent, airFilter, c.harmonics)));
            c.level = std::max (c.level * levelDecay, std::abs (x));
            audio[ch][n] = static_cast<float> (x + amount * added);
        }
    }
}
