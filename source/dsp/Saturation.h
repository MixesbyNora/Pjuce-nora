#pragma once

#include <algorithm>
#include <cmath>

// How much each tube and transformer is distorting right now, in percent, for the
// panel's saturation lights (docs/SaturationLight.md). Each stage reports from its own
// working point as it runs, so everything that drives it counts. The laws are fits to
// steady tones through each stage alone; SaturationTests holds them to the audio.
namespace Saturation
{
// The tubes and irons are looked at about 48,000 times a second however high the
// internal rate: enough for a light, at a quarter of the cost.
inline int stride (double sampleRate) noexcept { return std::max (1, static_cast<int> (sampleRate / 48000.0 + 0.5)); }
// Per look, for the levels held across a few cycles of bass.
inline double levelDecay (double looksPerSecond) noexcept { return std::exp (-1.0 / (0.3 * looksPerSecond)); }
// A saturating core's extra magnetizing current drops a voltage across the winding.
// `core` is the peak magnetizing current over the curve's knee, `level` the peak voltage,
// `slope` the core's saturation / knee and `loss` the winding, all in the circuit's
// normalized units, with the driving tube's resistance in it. Only the current past the core's straight part counts, so the
// small constant hysteresis of quiet bass does not.
inline double iron (double core, double level, double knee, double slope, double loss) noexcept
{
    if (! (level > 1.0e-9)) return 0.0;
    const auto excess = core - (0.1 * core + slope * std::tanh (core)) / (0.1 + slope);
    return 100.0 * loss * std::min (knee * excess / (3.6 * level), 1.0); // Fully saturated, the current turns smooth again.
}
// The 12BH7 follower: its cathode running out of swing, or its current moving far from
// idle, which bends the voltage between grid and cathode (a saturating iron pulls hard
// on it). `level` is the swing held as the iron's voltage is.
inline double follower (double swing, double current, double level) noexcept
{
    const auto loaded = level > 1.0e-6 ? 0.36 * current * current / ((current + 0.35) * level) : 0.0;
    return std::max (loaded, 0.2 * swing + 11.0 * std::max (0.0, swing - 0.7));
}
// The 5751, by its peak grid voltage: second harmonic, in proportion.
inline double amplifier (double gridVolts) noexcept { return 5.9 * gridVolts; }
// The gain tubes: the bend of their curve at this bias (`bend`, percent per volt
// squared) with what the pair's imbalance leaves of its slope (`tilt`, percent per
// volt), or grid current once the swing carries the grids positive.
inline double gainTube (double swing, double bias, double bend, double tilt) noexcept
{
    const auto squared = swing * swing;
    const auto third = bend * squared / (1.0 + squared / 8.0), second = tilt * swing;
    return std::max (std::sqrt (third * third + second * second), 4.5 * (bias + swing + 0.4));
}
// How much of a path's distortion is heard once it is blended with a clean one: its
// share of the level, `mix` of `wet` against the rest of `clean`.
inline double share (double mix, double wet, double clean) noexcept
{
    if (mix >= 1.0) return 1.0;
    const auto heard = mix * wet, total = heard + (1.0 - mix) * clean;
    return total > 1.0e-9 ? heard / total : 0.0;
}
// The light: unlit to 0.1 %, full green at 0.3 %, orange at 1 % and red from 3 %.
inline float heatFor (float percent) noexcept
{
    return percent > 0.1f ? std::min (3.0f, 2.0f * (std::log10 (percent) + 1.0f)) : 0.0f;
}
}
