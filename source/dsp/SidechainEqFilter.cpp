#include "SidechainEqFilter.h"
#include <juce_core/juce_core.h>
#include <complex>

bool SidechainEqFilter::Shape::passesThrough() const noexcept
{
    return juce::exactlyEqual (direct, 1.0) && juce::exactlyEqual (bandMix, 0.0) && juce::exactlyEqual (lowMix, 0.0);
}

bool SidechainEqFilter::hasEffect (std::size_t band, const SidechainEq::Band& b) noexcept
{
    return b.on && (SidechainEq::isCut (band) || std::abs (b.gainDb) >= 0.05f);
}

double SidechainEqFilter::frequencyWithin (const SidechainEq::Band& b, double sampleRate) noexcept
{
    return juce::jlimit (10.0, sampleRate * 0.45, static_cast<double> (b.frequencyHz));
}

SidechainEqFilter::Shape SidechainEqFilter::shapeOf (std::size_t band, const SidechainEq::Band& b, double sampleRate) noexcept
{
    const auto tuning = std::tan (juce::MathConstants<double>::pi * frequencyWithin (b, sampleRate) / sampleRate);
    const auto damping = 1.0 / static_cast<double> (b.q);
    if (band == SidechainEq::highPassBand) return { tuning, damping, 1.0, -damping, -1.0 };
    if (band == SidechainEq::lowPassBand) return { tuning, damping, 0.0, 0.0, 1.0 };
    const auto a = std::pow (10.0, static_cast<double> (b.gainDb) / 40.0);
    if (b.shape == SidechainEq::lowShelf) return { tuning / std::sqrt (a), damping, 1.0, damping * (a - 1.0), a * a - 1.0 };
    if (b.shape == SidechainEq::highShelf) return { tuning * std::sqrt (a), damping, a * a, damping * (1.0 - a) * a, 1.0 - a * a };
    return { tuning, damping / a, 1.0, damping / a * (a * a - 1.0), 0.0 };
}

SidechainEqFilter::Coefficients SidechainEqFilter::design (std::size_t band, const SidechainEq::Band& b, double sampleRate) noexcept
{
    using Type = SidechainFilterSettings::Type;
    if (! hasEffect (band, b)) return {};
    const auto type = band == SidechainEq::highPassBand ? Type::highPass
        : band == SidechainEq::lowPassBand ? Type::lowPass
        : b.shape == SidechainEq::lowShelf ? Type::lowShelf
        : b.shape == SidechainEq::highShelf ? Type::highShelf : Type::peak;
    return SidechainFilter::design ({ type, frequencyWithin (b, sampleRate), static_cast<double> (b.gainDb), static_cast<double> (b.q) }, sampleRate);
}

double SidechainEqFilter::decibelsAt (const Coefficients& c, double frequencyHz, double sampleRate) noexcept
{
    const auto z = std::polar (1.0, -juce::MathConstants<double>::twoPi * frequencyHz / sampleRate);
    const auto power = std::norm (c.b0 + z * (c.b1 + z * c.b2)) / std::norm (1.0 + z * (c.a1 + z * c.a2));
    return 10.0 * std::log10 (std::max (power, 1.0e-12));
}

void SidechainEqFilter::prepare (double sampleRate) noexcept
{
    rate = sampleRate;
    restart();
}

void SidechainEqFilter::restart() noexcept
{
    filters = {};
    fresh = true;
}

void SidechainEqFilter::set (const SidechainEq::Settings& wanted) noexcept
{
    if (! fresh && wanted == settings)
    {
        if (ringing && glideLeft == 0) findActive();
        return;
    }
    glideLeft = fresh ? 0 : juce::jmax (1, juce::roundToInt (glideSeconds * rate));
    const auto share = fresh ? 0.0 : 1.0 / glideLeft;
    for (std::size_t band = 0; band < filters.size(); ++band)
    {
        auto& f = filters[band];
        if (hasEffect (band, wanted[band]))
        {
            f.target = shapeOf (band, wanted[band], rate);
            // Coming in, it is tuned at once and only its share of the sound fades.
            if (f.now.passesThrough())
            {
                f.now.tuning = f.target.tuning;
                f.now.damping = f.target.damping;
            }
        }
        else
        {
            // Going out, it fades where it is.
            f.target = { f.now.tuning, f.now.damping, 1.0, 0.0, 0.0 };
        }
        if (fresh) f.now = f.target;
        f.step = { (f.target.tuning - f.now.tuning) * share, (f.target.damping - f.now.damping) * share, (f.target.direct - f.now.direct) * share,
            (f.target.bandMix - f.now.bandMix) * share, (f.target.lowMix - f.now.lowMix) * share };
        f.solve();
    }
    settings = wanted;
    fresh = false;
    findActive();
}

void SidechainEqFilter::glide() noexcept
{
    const auto done = --glideLeft == 0;
    for (std::size_t i = 0; i < activeCount; ++i)
    {
        auto& f = filters[active[i]];
        if (done) f.now = f.target;
        else
        {
            f.now.tuning += f.step.tuning;
            f.now.damping += f.step.damping;
            f.now.direct += f.step.direct;
            f.now.bandMix += f.step.bandMix;
            f.now.lowMix += f.step.lowMix;
        }
        f.solve();
    }
    if (done) findActive();
}

void SidechainEqFilter::findActive() noexcept
{
    activeCount = 0;
    ringing = false;
    for (std::size_t band = 0; band < filters.size(); ++band)
    {
        auto& f = filters[band];
        const auto rings = ! f.isSilent();
        if (! f.now.passesThrough() || (glideLeft > 0 && ! f.target.passesThrough()) || rings)
        {
            active[activeCount++] = band;
            ringing = ringing || (f.now.passesThrough() && rings);
        }
        else
            f.first = f.second = 0.0;
    }
}
