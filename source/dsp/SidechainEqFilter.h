#pragma once

#include "../SidechainEq.h"
#include "SidechainFilter.h"
#include <cmath>

// One channel of the USER sidechain EQ: up to eight plain second-order filters in series,
// on the detector's copy only (docs/SidechainEq.md). A band that does nothing (off, or at
// 0 dB) costs nothing, and a flat EQ passes the sample through exactly.
//
// They are the fixed modes' RBJ filters in state-variable form, because a change glides
// over 10 ms: every step on the way is then an ordinary filter between the two, where
// blending biquad coefficients can ring far above both. The band's gain is applied on the
// way in, so what the filter still holds is at output level and a change can't magnify it.
// Switching a band on or off fades between the plain signal and the filter.
class SidechainEqFilter
{
public:
    using Coefficients = DoubleBiquad::Coefficients;
    static constexpr double glideSeconds = 0.01;

    void prepare (double sampleRate) noexcept;
    void set (const SidechainEq::Settings&) noexcept;
    // Clears the filters' memory and takes the next settings at once, without a glide.
    void restart() noexcept;
    double processSample (double sample) noexcept
    {
        if (glideLeft > 0) glide();
        for (std::size_t i = 0; i < activeCount; ++i)
        {
            auto& f = filters[active[i]];
            const auto& s = f.now;
            const auto lowIn = s.lowMix * sample;
            const auto shaped = f.scale * (f.first + s.tuning * (s.bandMix * sample + f.second + s.tuning * lowIn));
            const auto held = f.second + s.tuning * (lowIn - shaped);
            f.first = 2.0 * shaped - f.first;
            f.second = 2.0 * held - f.second;
            sample = s.direct * sample + shaped;
        }
        return sample;
    }
    std::size_t activeBands() const noexcept { return activeCount; }

    // What a band's settings come to at this rate; nothing when the band has no effect.
    static bool hasEffect (std::size_t band, const SidechainEq::Band&) noexcept;
    // The same filter as a biquad, and its level at a frequency, for the panel's curve.
    static Coefficients design (std::size_t band, const SidechainEq::Band&, double sampleRate) noexcept;
    static double decibelsAt (const Coefficients&, double frequencyHz, double sampleRate) noexcept;

private:
    // The tuning, the damping, and how much of the input, a band-pass and a low-pass make it up.
    struct Shape
    {
        double tuning = 0.0, damping = 1.0, direct = 1.0, bandMix = 0.0, lowMix = 0.0;
        bool passesThrough() const noexcept;
    };
    struct Filter
    {
        void solve() noexcept { scale = 1.0 / (1.0 + now.tuning * (now.tuning + now.damping)); }
        // A band faded out still rings on at its own pace.
        bool isSilent() const noexcept { return std::abs (first) + std::abs (second) < 1.0e-9; }
        Shape now, target, step;
        double scale = 1.0;               // From `now`'s tuning and damping.
        double first = 0.0, second = 0.0; // Its memory.
    };
    static double frequencyWithin (const SidechainEq::Band&, double sampleRate) noexcept;
    static Shape shapeOf (std::size_t band, const SidechainEq::Band&, double sampleRate) noexcept;
    void glide() noexcept;
    void findActive() noexcept;

    double rate = 48000.0;
    bool fresh = true;
    SidechainEq::Settings settings {};
    std::array<Filter, SidechainEq::bandCount> filters {};
    std::array<std::size_t, SidechainEq::bandCount> active {};
    std::size_t activeCount = 0;
    int glideLeft = 0;
    bool ringing = false; // A band is active only until its memory has died away.
};
