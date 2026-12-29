#include "GainTube.h"
#include "Saturation.h"

namespace GainTube
{
namespace
{
ModuleSpike::TriodeCurrent evaluate (Tube tube, double plate, double grid) noexcept
{
    return tube == Tube::ge6386 ? ModuleSpike::variableMuCurrent (ModuleSpike::ge6386(), plate, grid)
                                : ModuleSpike::triodeCurrent (ModuleSpike::ge5670(), plate, grid);
}
}

Curve::Curve (Tube tubeType, double plateVolts, double quiescentGrid, double minimumGrid)
    : plate (plateVolts), quiescent (quiescentGrid), bottom (minimumGrid)
{
    const auto count = static_cast<std::size_t> ((top - bottom) / step) + 1;
    current.resize (count);
    slope.resize (count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto c = evaluate (tubeType, plate, bottom + static_cast<double> (i) * step);
        current[i] = c.ia;
        slope[i] = c.dVg;
    }
    gmQuiescent = evaluate (tubeType, plate, quiescent).dVg;
    // Bias for each gain reduction: gm(bias) / gm(quiescent) = 10^(-GR/20).
    // gm rises monotonically with grid voltage below the quiescent point.
    bias.resize (static_cast<std::size_t> (maximumReductionDb / reductionStep) + 1);
    for (std::size_t i = 0; i < bias.size(); ++i)
    {
        const auto target = gmQuiescent * std::pow (10.0, -static_cast<double> (i) * reductionStep / 20.0);
        double lo = bottom, hi = quiescent;
        for (int n = 0; n < 100; ++n)
        {
            const auto mid = 0.5 * (lo + hi);
            (evaluate (tubeType, plate, mid).dVg < target ? lo : hi) = mid;
        }
        bias[i] = 0.5 * (lo + hi);
    }
    // The second harmonic is gm' / (4 gm) of the swing, which a balanced pair cancels;
    // the third is gm'' / (24 gm) of the squared swing.
    bend.resize (bias.size());
    tilt.resize (bias.size());
    for (std::size_t i = 0; i < bend.size(); ++i)
    {
        constexpr auto h = 0.1;
        const auto gm = [&] (double grid) { return evaluate (tubeType, plate, grid).dVg; };
        bend[i] = 100.0 * std::abs (gm (bias[i] + h) - 2.0 * gm (bias[i]) + gm (bias[i] - h)) / (h * h * 24.0 * gm (bias[i]));
        tilt[i] = 100.0 * std::abs (gm (bias[i] + h) - gm (bias[i] - h)) / (2.0 * h * 4.0 * gm (bias[i]));
    }
}

namespace
{
// Grid voltage against driving voltage, shared by both tubes (one grid law),
// tabulated once for linear interpolation; beyond it the last slope continues.
struct GridClamp
{
    static constexpr double low = -80.0, high = 40.0, step = 0.002;
    std::vector<double> grid;
    GridClamp()
    {
        grid.resize (static_cast<std::size_t> ((high - low) / step) + 1);
        auto vg = low;
        for (std::size_t i = 0; i < grid.size(); ++i)
        {
            const auto drive = low + static_cast<double> (i) * step;
            // vg + R Ig(vg) rises monotonically with vg: Newton from the last answer.
            for (int n = 0; n < 50; ++n)
            {
                const auto g = ModuleSpike::gridCurrent (vg);
                const auto residual = vg + Curve::sourceOhms * g.ig - drive;
                if (std::abs (residual) < 1.0e-12) break;
                vg = std::min (vg - residual / (1 + Curve::sourceOhms * g.slope), drive);
            }
            grid[i] = vg;
        }
    }
};
const GridClamp& clamp()
{
    static const GridClamp table;
    return table;
}
}

double Curve::gridFor (double drive) noexcept
{
    const auto& t = clamp();
    const auto position = (drive - GridClamp::low) / GridClamp::step;
    const auto last = t.grid.size() - 1;
    if (! (position > 0)) return drive; // Far below cut-off: no grid current.
    if (position >= static_cast<double> (last))
        return t.grid[last] + (drive - GridClamp::high) * (t.grid[last] - t.grid[last - 1]) / GridClamp::step;
    const auto i = static_cast<std::size_t> (position);
    const auto f = position - static_cast<double> (i);
    return t.grid[i] + f * (t.grid[i + 1] - t.grid[i]);
}

double Curve::currentAt (double grid) const noexcept
{
    const auto position = (grid - bottom) / step;
    const auto last = current.size() - 1;
    // Linear beyond the table (grid far past cut-off or far positive).
    if (! (position > 0)) return std::max (0.0, current.front() + (grid - bottom) * slope.front());
    if (position >= static_cast<double> (last)) return current[last] + (grid - (bottom + static_cast<double> (last) * step)) * slope[last];
    const auto i = static_cast<std::size_t> (position);
    const auto t = position - static_cast<double> (i);
    const auto t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * current[i] + (t3 - 2 * t2 + t) * step * slope[i]
         + (-2 * t3 + 3 * t2) * current[i + 1] + (t3 - t2) * step * slope[i + 1];
}

double Curve::gmAt (double grid) const noexcept
{
    const auto position = std::clamp ((grid - bottom) / step, 0.0, static_cast<double> (slope.size() - 1));
    const auto i = std::min (static_cast<std::size_t> (position), slope.size() - 2);
    const auto t = position - static_cast<double> (i);
    return slope[i] + t * (slope[i + 1] - slope[i]);
}

double Curve::atReduction (const std::vector<double>& table, double reductionDb) const noexcept
{
    const auto position = std::clamp (reductionDb / reductionStep, 0.0, static_cast<double> (table.size() - 1));
    const auto i = std::min (static_cast<std::size_t> (position), table.size() - 2);
    const auto t = position - static_cast<double> (i);
    return table[i] + t * (table[i + 1] - table[i]);
}
double Curve::biasFor (double reductionDb) const noexcept { return atReduction (bias, reductionDb); }
double Curve::bendFor (double reductionDb) const noexcept { return atReduction (bend, reductionDb); }
double Curve::tiltFor (double reductionDb) const noexcept { return atReduction (tilt, reductionDb); }

double Curve::gainFor (double controlVolts) const noexcept
{
    const auto ratio = gmAt (quiescent - std::max (controlVolts, 0.0)) / gmQuiescent;
    return std::clamp (ratio, 1.0e-3, 1.0); // 1e-3: maximumReductionDb.
}

double Curve::reductionFor (double controlVolts) const noexcept
{
    return -20.0 * std::log10 (gainFor (controlVolts));
}

const Curve& curve (Tube tube) noexcept
{
    static const Curve ge5670 (Tube::ge5670, 150.0, -1.968, -30.0);
    static const Curve ge6386 (Tube::ge6386, 100.0, -1.92, -80.0);
    clamp(); // Built with the curves, never on the audio thread.
    return tube == Tube::ge6386 ? ge6386 : ge5670;
}

void Cell::configure (Settings settings) noexcept
{
    tube = &curve (settings.tube);
    gridVolts = defaultGridVolts * std::pow (10.0, settings.gridLevelDb / 20.0);
    second = 1.0 + settings.imbalance;
    offset = settings.gridOffset;
    current = settings.currentScale;
    // The pair is balanced (trimmed) at idle, as a technician would: imbalance then
    // shows as even harmonics and as thump when the bias moves.
    const auto idleGrid = tube->quiescentGrid() + offset;
    const auto idle = current * tube->currentAt (idleGrid);
    idleOffset = idle - second * idle;
    // Small-signal gain is gm(bias) / gm(quiescent): (1 + second) sections share it.
    // A channel's own tubes are trimmed to unity at idle; they track differently
    // under gain reduction (docs/ChannelMismatch.md).
    const auto gm = std::abs (offset) > 0.0 ? tube->gmAt (idleGrid) : tube->quiescentGm();
    scale = 1.0 / (gridVolts * current * gm * (1.0 + second));
}

double Cell::process (double x, double reductionDb, double gridGain) const noexcept
{
    const auto bias = tube->biasFor (reductionDb) + offset;
    const auto swing = gridVolts * gridGain * x;
    // Each grid is driven through the source; driven positive, it draws current
    // and its peaks round off (the bias is grid-to-cathode, so the cathode is 0 V here).
    return (current * (tube->currentAt (Curve::gridFor (bias + swing)) - second * tube->currentAt (Curve::gridFor (bias - swing))) - idleOffset) * scale / gridGain;
}

double Cell::distortion (double x, double reductionDb, double gridGain) const noexcept
{
    return Saturation::gainTube (std::abs (gridVolts * gridGain * x), tube->biasFor (reductionDb) + offset, tube->bendFor (reductionDb),
        tube->tiltFor (reductionDb) * std::abs (second - 1.0) / (second + 1.0));
}
}
