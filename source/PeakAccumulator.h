#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

struct PeakAccumulator
{
    static_assert (std::atomic<float>::is_always_lock_free);

    static float findPeak (const float* samples, int count) noexcept
    {
        auto peak = 0.0f;
        for (int i = 0; i < count; ++i)
            peak = std::max (peak, std::abs (samples[i]));
        return peak;
    }

    static void publish (std::atomic<float>& destination, float peak) noexcept
    {
        auto previous = destination.load (std::memory_order_relaxed);
        while (peak > previous
            && ! destination.compare_exchange_weak (previous, peak,
                std::memory_order_relaxed, std::memory_order_relaxed))
        {
        }
    }

    static float read (std::atomic<float>& source) noexcept
    {
        return source.exchange (0.0f, std::memory_order_relaxed);
    }
};

struct LevelMeterPeaks
{
    struct Readings { float inL, inR, outL, outR; };
    std::atomic<float> inL { 0.0f }, inR { 0.0f }, outL { 0.0f }, outR { 0.0f };
    // Each channel's distortion from its tubes and transformers, in percent.
    std::array<std::atomic<float>, 2> saturation {};
    std::array<std::atomic<float>, 2> reductionDb {}; // Each channel's, as a positive number.

    // Counts the blocks, so that a look between two of them can be told from silence.
    std::atomic<std::uint32_t> blocks { 0 };

    Readings read() noexcept
    {
        return { PeakAccumulator::read (inL), PeakAccumulator::read (inR),
            PeakAccumulator::read (outL), PeakAccumulator::read (outR) };
    }
    std::array<float, 2> readSaturation() noexcept { return { PeakAccumulator::read (saturation[0]), PeakAccumulator::read (saturation[1]) }; }

    std::array<float, 2> readReductionDb() noexcept { return { PeakAccumulator::read (reductionDb[0]), PeakAccumulator::read (reductionDb[1]) }; }

    void reset() noexcept
    {
        inL.store (0.0f, std::memory_order_relaxed);
        inR.store (0.0f, std::memory_order_relaxed);
        outL.store (0.0f, std::memory_order_relaxed);
        outR.store (0.0f, std::memory_order_relaxed);
        for (auto& s : saturation) s.store (0.0f, std::memory_order_relaxed);
        for (auto& r : reductionDb) r.store (0.0f, std::memory_order_relaxed);
    }
};
