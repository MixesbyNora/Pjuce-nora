#pragma once

#include <algorithm>
#include <cmath>

// Pure display state: no JUCE UI, processor, timer, or audio-thread interaction.
class MeterBallistics
{
public:
    static constexpr float floorDb = -60.0f;
    static constexpr float ceilingDb = 6.0f;
    static constexpr float releaseDbPerSecond = 24.0f;
    static constexpr double holdSeconds = 1.5;

    void update (float incomingDb, double elapsedSeconds) noexcept
    {
        const auto elapsed = std::max (0.0, elapsedSeconds);
        const auto target = std::clamp (incomingDb, floorDb, ceilingDb);
        const auto fall = releaseDbPerSecond * static_cast<float> (elapsed);
        levelDb = std::max (target, levelDb - fall);
        if (target >= peakDb)
        {
            peakDb = target;
            holdRemaining = holdSeconds;
        }
        else
        {
            const auto fallingSeconds = std::max (0.0, elapsed - holdRemaining);
            holdRemaining = std::max (0.0, holdRemaining - elapsed);
            peakDb = std::max (levelDb,
                peakDb - releaseDbPerSecond * static_cast<float> (fallingSeconds));
        }
    }

    float getLevelDb() const noexcept { return levelDb; }
    float getPeakDb() const noexcept { return peakDb; }

private:
    float levelDb = floorDb;
    float peakDb = floorDb;
    double holdRemaining = 0.0;
};

// How a VU meter's needle moves, in dB. Levels move it like a VU meter's: 99% in 300 ms.
// Gain reduction, a negative reading, may be over before that, so the needle goes to its
// deepest point quickly, stays just long enough to arrive, and returns like a VU meter's.
class VuNeedle
{
public:
    static constexpr double timeConstantSeconds = 0.065, deeperSeconds = 0.015, holdSeconds = 0.1;
    // Its stops: beyond them it would first have to come back before it moves.
    static constexpr float lowest = -20.0f, highest = 4.5f;

    float update (float reading, bool isReduction, double elapsedSeconds) noexcept
    {
        reading = std::clamp (reading, lowest, highest);
        const auto elapsed = std::max (0.0, elapsedSeconds);
        // Only a deeper reading holds: the same one again may be a block seen twice.
        const auto deeper = isReduction && reading < deepest;
        if (! isReduction || deeper || holdRemaining <= 0.0) deepest = reading;
        holdRemaining = deeper ? holdSeconds : isReduction ? holdRemaining - elapsed : 0.0;
        const auto seconds = isReduction && deepest < shown ? deeperSeconds : timeConstantSeconds;
        shown += (deepest - shown) * static_cast<float> (1.0 - std::exp (-elapsed / seconds));
        return shown;
    }

private:
    float shown = 0.0f, deepest = 0.0f;
    double holdRemaining = 0.0;
};
