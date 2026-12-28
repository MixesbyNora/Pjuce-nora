#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>

// The USER sidechain EQ's bands and their ranges (docs/SidechainEq.md). It shapes only
// what the compressor listens to. Eight bands in the order the panel shows them: HP, 1 to
// 6, LP. Each channel has its own set; linked, channel 1's serves both.
namespace SidechainEq
{
inline constexpr std::size_t bandCount = 8, highPassBand = 0, lowPassBand = bandCount - 1;
inline constexpr bool isCut (std::size_t band) noexcept { return band == highPassBand || band == lowPassBand; }

enum Shape { lowShelf, peak, highShelf };
inline constexpr std::array shapeNames { "Low Shelf", "Peak", "High Shelf" };
inline constexpr std::array bandNames { "HP", "1", "2", "3", "4", "5", "6", "LP" };

inline constexpr float minimumHz = 20.0f, maximumHz = 20000.0f, maximumGainDb = 12.0f, minimumQ = 0.1f, maximumQ = 10.0f;

struct Band
{
    bool on = true;
    int shape = peak;
    float frequencyHz = 1000.0f, gainDb = 0.0f, q = 1.0f;
    // The same settings exactly.
    bool operator== (const Band& other) const noexcept
    {
        const auto bits = [] (float v) { return std::bit_cast<std::uint32_t> (v); };
        return on == other.on && shape == other.shape && bits (frequencyHz) == bits (other.frequencyHz)
            && bits (gainDb) == bits (other.gainDb) && bits (q) == bits (other.q);
    }
};
using Settings = std::array<Band, bandCount>;

// Flat until it is touched: the cuts start off, the six bands on at 0 dB.
inline constexpr Settings defaults { {
    { false, peak, 40.0f, 0.0f, 0.71f },
    { true, peak, 100.0f }, { true, peak, 250.0f }, { true, peak, 600.0f }, { true, peak, 1800.0f }, { true, peak, 4500.0f }, { true, peak, 10000.0f },
    { false, peak, 16000.0f, 0.0f, 0.71f } } };

// Host parameters. The filter choice keeps its seven positions, so recorded automation
// keeps its meaning, and USER is its own switch over it (docs/SidechainEq.md).
enum Field { on, shape, frequency, gain, q };
inline constexpr std::array fieldIds { "On", "Shape", "Freq", "Gain", "Q" };
inline constexpr std::array fieldNames { "On", "Shape", "Freq", "Gain", "Q" };
inline constexpr bool hasField (std::size_t band, Field field) noexcept { return ! isCut (band) || (field != shape && field != gain); }
inline std::string parameterId (std::size_t channel, std::size_t band, Field field)
{
    return std::string (channel == 0 ? "scEq" : "scEq2") + "Band" + bandNames[band] + fieldIds[static_cast<std::size_t> (field)];
}
inline constexpr std::array<const char*, 2> userIds { "scUser", "scUser2" };
inline constexpr const char* linkId = "scEqLink";
// The Filter knob's eighth position, after SidechainFilterSettings' seven.
inline constexpr int userMode = 7;
}
