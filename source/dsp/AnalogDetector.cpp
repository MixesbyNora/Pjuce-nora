#include "AnalogDetector.h"
#include <algorithm>
#include <cmath>

namespace
{
// The 12AL5 law tabulated (cubic Hermite with its slope), shared and built once
// at prepare. Below -1.5 V a unit passes under 1e-8 A: nothing next to the
// release resistor's current. Past the table, the law itself.
constexpr double lowestVolts = -1.5;
const ModuleSpike::HermiteTable& diodeTable() noexcept
{
    static const ModuleSpike::HermiteTable table (lowestVolts, 80.0, 0.005, [] (double v)
    {
        const auto d = ModuleSpike::diodeCurrent (ModuleSpike::tungSol12al5(), v);
        return ModuleSpike::HermiteTable::Knot { d.i, d.slope };
    });
    return table;
}
ModuleSpike::HermiteTable::Knot conduction (double v) noexcept
{
    const auto& table = diodeTable();
    if (table.contains (v)) return table (v);
    const auto d = ModuleSpike::diodeCurrent (ModuleSpike::tungSol12al5(), v);
    return { d.i, d.slope };
}
}

void AnalogDetector::prepare (double sampleRate) noexcept
{
    dt = 1.0 / sampleRate;
    diodeTable();
    for (int ch = 0; ch < 2; ++ch) configure (ch, {});
    reset();
}

void AnalogDetector::configure (int channel, const Settings& s) noexcept
{
    auto& n = networks[static_cast<std::size_t> (channel)];
    n.scale = sidechainVolts * std::pow (10.0, s.sidechainGainDb / 20.0);
    n.delay = n.scale * std::pow (10.0, s.thresholdDb / 20.0);
    n.attackOhms = attackScale * s.attackMs * 1.0e-3 / timingFarads;
    const auto m = std::clamp (s.releaseMod, 0.0, 0.95);
    const auto release = s.releaseMs * 1.0e-3;
    const auto fastSeconds = std::min (release, std::max (fastestReleaseMs * 1.0e-3, 0.1 * release));
    // dt / C for each capacitor (1 / Cf = m / C, 1 / Cs = (1 - m) / C), and dt / (R C).
    n.fastCharge = dt * m / timingFarads;
    n.slowCharge = dt * (1 - m) / timingFarads;
    n.fastLeak = m > 0 ? dt / fastSeconds : 0.0;
    n.slowLeak = dt / release;
    n.dcOhms = (fastSeconds * m + release * (1 - m)) / timingFarads; // Rf + Rs.
    updateLink();
}

void AnalogDetector::setLink (double amount) noexcept
{
    link = std::clamp (amount, 0.0, 1.0);
    updateLink();
}

void AnalogDetector::updateLink() noexcept
{
    // k of one control voltage reaches the other through Rlink = R (1 - k) / k; Linked
    // is a near short (1e-6 R), which the implicit step below handles.
    const auto dc = 0.5 * (networks[0].dcOhms + networks[1].dcOhms);
    linkSiemens = link > 0 ? 1.0 / (dc * std::max (1.0e-6, (1.0 - link) / link)) : 0.0;
}

void AnalogDetector::reset (double controlVolts) noexcept
{
    for (int ch = 0; ch < 2; ++ch) reset (ch, controlVolts);
}

void AnalogDetector::reset (int channel, double controlVolts) noexcept
{
    auto& n = networks[static_cast<std::size_t> (channel)];
    n.fast = 0;
    n.slow = controlVolts;
    n.diode = 0;
}

void AnalogDetector::continueFrom (const AnalogDetector& other) noexcept
{
    for (std::size_t ch = 0; ch < networks.size(); ++ch)
    {
        networks[ch].fast = other.networks[ch].fast;
        networks[ch].slow = other.networks[ch].slow;
        networks[ch].diode = other.networks[ch].diode;
    }
}

void AnalogDetector::conduct (Network& n, double sidechain, double& current, double& conductance) noexcept
{
    current = conductance = 0;
    const auto w = std::abs (sidechain * n.scale) - n.delay - (n.fast + n.slow); // Volts across Ra and the diode.
    auto& u = n.diode;
    if (! (w > lowestVolts)) { u = w; return; }
    // u + Ra I(u) = w rises monotonically in u; the root lies in [w - Ra I(w), w].
    double hi = w, lo = w - n.attackOhms * conduction (w).f;
    u = std::clamp (u, lo, hi);
    for (int i = 0; i < 30; ++i)
    {
        const auto d = conduction (u);
        const auto residual = u + n.attackOhms * d.f - w;
        (residual > 0 ? hi : lo) = u;
        auto next = u - residual / (1 + n.attackOhms * d.d);
        if (! (next >= lo && next <= hi)) next = 0.5 * (lo + hi);
        const auto done = std::abs (next - u) < 1.0e-9;
        u = next;
        if (done) break;
    }
    const auto d = conduction (u);
    current = d.f;
    conductance = d.d / (1 + n.attackOhms * d.d);
}

std::array<double, 2> AnalogDetector::process (const double* sidechain, int channels, std::array<double, 2> calibrationGain) noexcept
{
    // Diode currents at the present control voltages, linearized, so the step is
    // implicit in the diodes too. A mono signal drives channel 1's network alone.
    std::array<double, 2> current {}, conductance {};
    for (int ch = 0; ch < std::min (channels, 2); ++ch)
        conduct (networks[static_cast<std::size_t> (ch)], sidechain[ch] * calibrationGain[static_cast<std::size_t> (ch)], current[static_cast<std::size_t> (ch)], conductance[static_cast<std::size_t> (ch)]);
    const auto g = channels >= 2 ? linkSiemens : 0.0;
    if (! (g > 0.0))
    {
        // Unlinked: each network's two capacitors alone (a 2x2 step each).
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            auto& n = networks[ch];
            const auto a11 = 1 + n.fastCharge * conductance[ch] + n.fastLeak, a12 = n.fastCharge * conductance[ch];
            const auto a21 = n.slowCharge * conductance[ch], a22 = 1 + n.slowCharge * conductance[ch] + n.slowLeak;
            const auto b1 = n.fastCharge * current[ch] - n.fastLeak * n.fast, b2 = n.slowCharge * current[ch] - n.slowLeak * n.slow;
            const auto determinant = a11 * a22 - a12 * a21;
            n.fast = std::max (0.0, n.fast + (b1 * a22 - a12 * b2) / determinant);
            n.slow = std::max (0.0, n.slow + (a11 * b2 - a21 * b1) / determinant);
        }
        return { controlVolts (0), controlVolts (1) };
    }
    const auto& n1 = networks[0];
    const auto& n2 = networks[1];
    const auto difference = (n1.fast + n1.slow) - (n2.fast + n2.slow);
    // Backward Euler on all four capacitors (x fast, y slow steps of each network),
    // with the link current from network 1 to 2, g (V1 + x1 + y1 - V2 - x2 - y2):
    //   x = dt / Cf (I - G (x + y) -+ link) - dt / (Rf Cf) (Vf + x), likewise y.
    double a[4][5] {};
    const auto rows = [&] (int base, const Network& n, double i, double gd, double sign)
    {
        const std::array<double, 2> charge { n.fastCharge, n.slowCharge }, leak { n.fastLeak, n.slowLeak }, state { n.fast, n.slow };
        const auto other = 2 - base;
        for (std::size_t r = 0; r < 2; ++r)
        {
            auto* row = a[base + static_cast<int> (r)];
            const auto p = charge[r];
            row[base] += p * (gd + g);
            row[base + 1] += p * (gd + g);
            row[base + static_cast<int> (r)] += 1 + leak[r];
            row[other] -= p * g;
            row[other + 1] -= p * g;
            row[4] = p * (i - sign * g * difference) - leak[r] * state[r];
        }
    };
    rows (0, n1, current[0], conductance[0], 1.0);
    rows (2, n2, current[1], conductance[1], -1.0);
    // Gaussian elimination with partial pivoting.
    for (int c = 0; c < 4; ++c)
    {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
            if (std::abs (a[r][c]) > std::abs (a[pivot][c])) pivot = r;
        if (pivot != c)
            for (int k = 0; k < 5; ++k) std::swap (a[c][k], a[pivot][k]);
        for (int r = c + 1; r < 4; ++r)
        {
            const auto f = a[r][c] / a[c][c];
            for (int k = c; k < 5; ++k) a[r][k] -= f * a[c][k];
        }
    }
    std::array<double, 4> z {};
    for (int r = 3; r >= 0; --r)
    {
        auto sum = a[r][4];
        for (int k = r + 1; k < 4; ++k) sum -= a[r][k] * z[static_cast<std::size_t> (k)];
        z[static_cast<std::size_t> (r)] = sum / a[r][r];
    }
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        auto& n = networks[ch];
        n.fast = std::max (0.0, n.fast + z[2 * ch]);
        n.slow = std::max (0.0, n.slow + z[2 * ch + 1]);
    }
    return { controlVolts (0), controlVolts (1) };
}
