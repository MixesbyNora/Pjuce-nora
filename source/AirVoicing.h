#pragma once

#include "Voicing.h"

// Air tube workbench: the 6BA6 split-load bloom stage (owner decisions 2026-10-25,
// docs/Air.md). Each load's share is set as its effect at full bloom.
namespace AirVoicing
{
using Descriptor = Voicing::Descriptor;
struct Schema
{
    static constexpr int version = 1;
    static constexpr const char* model = "lumiere-air-tube-workbench-v1";
    static constexpr std::array<const char*, 0> retiredModels {};
    static constexpr std::array descriptors {
        // Where the cathode's air network starts (its high-pass corner).
        Descriptor { "airHz", "Air frequency", "Hz", 5000.0, 16000.0, 250.0, 9000.0, 0.6 },
        // The air band's lift at full bloom.
        Descriptor { "bloomDb", "Air bloom", "dB", 0.0, 12.0, 0.25, 6.0, 1.0 },
        // The plate's mid / high-mid (about 1-6 kHz) dip at full bloom.
        Descriptor { "midDipDb", "Mid dip", "dB", 0.0, 3.0, 0.1, 0.3, 1.0 },
        // The cathode's low (below about 90 Hz) lift at full bloom.
        Descriptor { "lowLiftDb", "Low lift", "dB", 0.0, 3.0, 0.1, 0.7, 1.0 },
        // Where the detector starts warming the tube; full bloom about 12 dB above.
        Descriptor { "thresholdDb", "Bloom threshold", "dB", -40.0, 0.0, 1.0, -24.0, 1.0 }
    };
};
inline constexpr std::size_t airFrequency = 0, bloom = 1, midDip = 2, lowLift = 3, threshold = 4;
using Word = Voicing::Word;
using Values = Voicing::Values<Schema>;
inline double dspValue (Values values, std::size_t i) noexcept { return Voicing::dspValue<Schema> (values, i); }
inline Word encode (Values values) noexcept { return Voicing::encode<Schema> (values); }
inline Values decode (Word word) noexcept { return Voicing::decode<Schema> (word); }
inline Values sanitized (Values values) noexcept { return Voicing::sanitized<Schema> (values); }
inline bool equal (Values a, Values b) noexcept { return Voicing::equal<Schema> (a, b); }
}
