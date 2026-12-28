#pragma once

#include <array>
#include <atomic>
#include <cstdint>

// The last 30 seconds for the Compression Visualizer: each moment's highest input and
// output level, gain reduction and what the detector hears, per channel (Left and Right, or Mid and Side in the
// M/S modes). The audio thread writes a fixed ring; any number of views read it, so it is
// there when the panel opens. No locks and no allocation.
class LevelHistory
{
public:
    static constexpr int momentsPerSecond = 38, seconds = 30, length = momentsPerSecond * seconds;
    struct Moment
    {
        std::array<float, 2> input {}, output {}, reductionDb {}; // Levels as gain.
        std::array<float, 2> sidechain {}; // The detector's signal, on the input's scale.
    };

    // With audio stopped. What has been heard stays.
    void prepare (double sampleRate) noexcept
    {
        samplesPerMoment = sampleRate > 0.0 ? sampleRate / momentsPerSecond : 1.0;
        filled = 0.0;
        pending = {};
    }

    // Audio thread: the highest levels over the last `samples`.
    void add (int samples, const Moment& block) noexcept
    {
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            pending.input[ch] = std::max (pending.input[ch], block.input[ch]);
            pending.output[ch] = std::max (pending.output[ch], block.output[ch]);
            pending.reductionDb[ch] = std::max (pending.reductionDb[ch], block.reductionDb[ch]);
            pending.sidechain[ch] = std::max (pending.sidechain[ch], block.sidechain[ch]);
        }
        filled += samples;
        // A block longer than a moment fills several; what is left over begins the next.
        for (; filled >= samplesPerMoment; filled -= samplesPerMoment)
        {
            publish (pending);
            pending = filled - samplesPerMoment > 0.0 ? block : Moment {};
        }
    }

    // How many moments there have been, ever.
    std::uint64_t count() const noexcept { return written.load (std::memory_order_acquire); }
    // One of the last `length`, by its number.
    Moment read (std::uint64_t number) const noexcept
    {
        const auto& slot = ring[static_cast<std::size_t> (number % ring.size())];
        const auto value = [&slot] (std::size_t i) { return slot[i].load (std::memory_order_relaxed); };
        return { { value (0), value (1) }, { value (2), value (3) }, { value (4), value (5) }, { value (6), value (7) } };
    }

private:
    void publish (const Moment& m) noexcept
    {
        const auto number = written.load (std::memory_order_relaxed);
        auto& slot = ring[static_cast<std::size_t> (number % ring.size())];
        const std::array values { m.input[0], m.input[1], m.output[0], m.output[1], m.reductionDb[0], m.reductionDb[1], m.sidechain[0], m.sidechain[1] };
        for (std::size_t i = 0; i < values.size(); ++i) slot[i].store (values[i], std::memory_order_relaxed);
        written.store (number + 1, std::memory_order_release);
    }

    static_assert (std::atomic<float>::is_always_lock_free && std::atomic<std::uint64_t>::is_always_lock_free);
    // Longer than the view, so the moments being read are never the one being written.
    std::array<std::array<std::atomic<float>, 8>, 2048> ring {};
    static_assert (2048 > length + 512);
    std::atomic<std::uint64_t> written { 0 };
    double samplesPerMoment = 48000.0 / momentsPerSecond, filled = 0.0;
    Moment pending;
};
