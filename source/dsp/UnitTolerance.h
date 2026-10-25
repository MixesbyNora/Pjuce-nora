#pragma once

#include <array>
#include <cmath>
#include <cstdint>

// The two channels of one unit as separate hardware (owner decision 2026-10-24,
// docs/ChannelMismatch.md): each part of each channel is drawn from its tolerance,
// reproducibly from the unit number, and scaled by Amount (0 = identical channels).
// The unit is calibrated, as after a service: idle levels are trimmed to match
// (Manley's channel gain balance), so the channels differ where real units do, in
// gain-reduction tracking, saturation, bass and distortion.
namespace UnitTolerance
{
// One channel's parts relative to nominal.
struct Channel
{
    double gainTubeGrid = 0;      // Volts added to the gain tubes' bias (cut-off spread).
    double gainTubeCurrent = 1;   // The pair's plate current.
    double gainTubeImbalance = 0; // Added to the pair's section imbalance.
    double ampDrive = 1;          // 5751 gain, level-trimmed: where it saturates.
    double followerCurrent = 1;   // 12BH7 quiescent current.
    double outputFlux = 1, outputLoss = 1; // VTB1148 flux capacity (saturation and knee), winding loss.
    double inputFlux = 1, inputLoss = 1;   // VTB9046 likewise.
    double sidechain = 1;         // The detector's drive from this channel.
};
// One standard deviation of each part at Amount 100%: stock parts, unmatched
// (inferred from typical tube bogey spreads and transformer tolerances).
struct Spread
{
    static constexpr double gainTubeGrid = 0.15, gainTubeCurrent = 0.08, gainTubeImbalance = 0.03, ampDrive = 0.06,
        followerCurrent = 0.08, flux = 0.03, loss = 0.05, sidechain = 0.05;
};
// A reproducible standard normal draw for (unit, part, channel), within 3 sigma.
inline double draw (std::uint32_t unit, std::uint32_t part, std::uint32_t channel) noexcept
{
    const auto mix = [] (std::uint64_t z)
    {
        z += 0x9e3779b97f4a7c15ULL;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    };
    const auto key = (static_cast<std::uint64_t> (unit) << 32) ^ (static_cast<std::uint64_t> (part) << 8) ^ channel;
    const auto a = mix (key), b = mix (a);
    const auto u1 = (static_cast<double> (a >> 11) + 0.5) / 9007199254740992.0, u2 = static_cast<double> (b >> 11) / 9007199254740992.0;
    const auto z = std::sqrt (-2.0 * std::log (u1)) * std::cos (6.283185307179586 * u2);
    return z > 3.0 ? 3.0 : z < -3.0 ? -3.0 : z;
}
// Both channels of unit `number` at `amount` (0-1). Amount 0 is exactly nominal.
inline std::array<Channel, 2> channelsFor (int number, double amount) noexcept
{
    std::array<Channel, 2> channels {};
    if (! (amount > 0)) return channels;
    const auto unit = static_cast<std::uint32_t> (number);
    for (std::uint32_t ch = 0; ch < 2; ++ch)
    {
        const auto scaled = [&] (std::uint32_t part, double sigma) { return 1.0 + amount * sigma * draw (unit, part, ch); };
        auto& c = channels[ch];
        c.gainTubeGrid = amount * Spread::gainTubeGrid * draw (unit, 1, ch);
        c.gainTubeCurrent = scaled (2, Spread::gainTubeCurrent);
        c.gainTubeImbalance = amount * Spread::gainTubeImbalance * draw (unit, 3, ch);
        c.ampDrive = scaled (4, Spread::ampDrive);
        c.followerCurrent = scaled (5, Spread::followerCurrent);
        c.outputFlux = scaled (6, Spread::flux);
        c.outputLoss = scaled (7, Spread::loss);
        c.inputFlux = scaled (8, Spread::flux);
        c.inputLoss = scaled (9, Spread::loss);
        c.sidechain = scaled (10, Spread::sidechain);
    }
    return channels;
}
// Equal within roundoff (the draws are deterministic, so equal units compare equal).
inline bool same (const Channel& a, const Channel& b) noexcept
{
    const auto near = [] (double x, double y) { return std::abs (x - y) < 1.0e-12; };
    return near (a.gainTubeGrid, b.gainTubeGrid) && near (a.gainTubeCurrent, b.gainTubeCurrent) && near (a.gainTubeImbalance, b.gainTubeImbalance)
        && near (a.ampDrive, b.ampDrive) && near (a.followerCurrent, b.followerCurrent) && near (a.outputFlux, b.outputFlux)
        && near (a.outputLoss, b.outputLoss) && near (a.inputFlux, b.inputFlux) && near (a.inputLoss, b.inputLoss) && near (a.sidechain, b.sidechain);
}
}
