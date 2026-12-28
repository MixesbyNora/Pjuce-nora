#pragma once

#include "modules/TransformerModule.h"
#include <algorithm>
#include <array>

// The top bar's oversampling menu (owner decision 2026-11-10, docs/Oversampling.md).
// AUTO, the default, is the engine's own amount: 4x, 2x or 1x by sample rate. A
// manual choice multiplies the host's rate by exactly that much, for the whole
// analog chain; x1 is no oversampling at all.
namespace OversamplingChoice
{
inline constexpr std::array names { "AUTO", "x1", "x2", "x4", "x8", "x16" };
inline constexpr std::array factors { 0, 1, 2, 4, 8, 16 }; // 0: by sample rate.
inline constexpr int automatic = 0, count = static_cast<int> (factors.size());

inline int bounded (int choice) noexcept { return choice >= 0 && choice < count ? choice : automatic; }
inline int factorFor (int choice, double sampleRate) noexcept
{
    const auto factor = factors[static_cast<std::size_t> (bounded (choice))];
    return factor > 0 ? factor : ModuleSpike::vtb1148OutputFactor (sampleRate);
}
}
