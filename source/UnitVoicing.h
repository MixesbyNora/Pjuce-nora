#pragma once

#include "Voicing.h"

// Unit workbench: the two channels as separate hardware (owner decision
// 2026-10-24, docs/ChannelMismatch.md).
namespace UnitVoicing
{
using Descriptor = Voicing::Descriptor;
struct Schema
{
    static constexpr int version = 1;
    static constexpr const char* model = "lumiere-unit-workbench-v1";
    static constexpr std::array<const char*, 0> retiredModels {};
    static constexpr std::array descriptors {
        // How far each part strays from nominal, per channel: 0% is two identical
        // channels, 100% stock parts unmatched. 25% is a matched pair (the default).
        Descriptor { "amountPercent", "Amount", "%", 0.0, 100.0, 1.0, 25.0, 1.0 },
        // Which unit: every number is a different, reproducible set of parts.
        Descriptor { "unitNumber", "Unit number", "", 1.0, 1000.0, 1.0, 1.0, 1.0 }
    };
};
inline constexpr std::size_t amount = 0, unitNumber = 1;
using Word = Voicing::Word;
using Values = Voicing::Values<Schema>;
inline double dspValue (Values values, std::size_t i) noexcept { return Voicing::dspValue<Schema> (values, i); }
inline Word encode (Values values) noexcept { return Voicing::encode<Schema> (values); }
inline Values decode (Word word) noexcept { return Voicing::decode<Schema> (word); }
inline Values sanitized (Values values) noexcept { return Voicing::sanitized<Schema> (values); }
inline bool equal (Values a, Values b) noexcept { return Voicing::equal<Schema> (a, b); }
}
