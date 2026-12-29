#include "VtbTransformerCore.h"
#include "AmpTube.h"
#include "Saturation.h"

namespace
{
// The 12BH7's grid network (inferred, docs/Overdrive.md, "Output grid current"):
// driven from the 5751's plate (Ra || rp), straight or through 0.1 uF into a
// 1 MOhm leak to the bias. The clamp uses the source's Thevenin resistance; the
// capacitor's trapezoidal term (about 26 Ohm at 192 kHz) is left out of it.
const ModuleSpike::ResistiveGrid& followerGridClamp (double grids, bool dcCoupled) noexcept
{
    const auto thevenin = [] (bool dc)
    {
        const ModuleSpike::StageDesign d;
        const auto source = AmpTube::stage().outputOhms();
        return dc ? source : 1 / (1 / source + 1 / d.gridLeakOhms);
    };
    static const ModuleSpike::ResistiveGrid one (thevenin (false), 1), two (thevenin (false), 2),
        oneDc (thevenin (true), 1), twoDc (thevenin (true), 2);
    if (dcCoupled) return grids > 1.5 ? twoDc : oneDc;
    return grids > 1.5 ? two : one;
}
}

ModuleSpike::TransformerParameters VtbTransformerCore::parametersFor (ModuleSpike::TransformerParameters p, TransformerVoicing::Values voice) noexcept
{
    const auto ratio = [&voice] (std::size_t i) { return std::pow (10.0, TransformerVoicing::dspValue (voice, i) / 20.0); };
    // Saturation and knee together: flux capacity moves, small-signal slope and
    // hysteresis stay (shunt Step 3b). Exactly 1 at 0 dB.
    const auto onset = ratio (TransformerVoicing::onset);
    p.saturation *= onset;
    p.knee *= onset;
    p.asymmetry = std::min (0.9, p.asymmetry * ratio (TransformerVoicing::evenHarmonics));
    p.width *= ratio (TransformerVoicing::grain);
    p.memory = std::min (1.0, p.memory * (TransformerVoicing::dspValue (voice, TransformerVoicing::memory) / 100.0));
    return p;
}
ModuleSpike::StageDesign VtbTransformerCore::designFor (TubeVoicing::Values voice, double currentScale) noexcept
{
    // A channel's tube drawing more or less current in the same circuit, as a design
    // at that current.
    auto d = TubeVoicing::dspValue (voice, TubeVoicing::wiring) < 0.5
        ? ModuleSpike::pushPullDesign (currentScale * TubeVoicing::dspValue (voice, TubeVoicing::plateCurrent) * 1.0e-3,
              TubeVoicing::dspValue (voice, TubeVoicing::coupling) * 1.0e-6, TubeVoicing::dspValue (voice, TubeVoicing::supply))
        : ModuleSpike::followerDesign (currentScale * TubeVoicing::dspValue (voice, TubeVoicing::plateCurrent) * 1.0e-3,
              TubeVoicing::dspValue (voice, TubeVoicing::coupling) * 1.0e-6, TubeVoicing::dspValue (voice, TubeVoicing::supply),
              TubeVoicing::dspValue (voice, TubeVoicing::sections));
    const auto grid = static_cast<int> (TubeVoicing::dspValue (voice, TubeVoicing::outputGrid) + 0.5);
    if (grid > 0)
    {
        d.gridDcCoupled = grid == 1;
        d.gridSourceOhms = AmpTube::stage().outputOhms();
        d.gridClamp = &followerGridClamp (d.pushPull ? 1.0 : d.sections, d.gridDcCoupled);
    }
    return d;
}
void VtbTransformerCore::configureBank (Bank& bank, Config config) noexcept
{
    const auto voiced = parametersFor (base, TransformerVoicing::decode (config.transformer));
    bank.config = config;
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        // This channel's iron: flux capacity moves saturation and knee together, as the
        // Onset voicing does.
        auto p = voiced;
        p.saturation *= parts[ch].flux;
        p.knee *= parts[ch].flux;
        p.loss *= parts[ch].loss;
        bank.knee[ch] = p.knee;
        bank.slope[ch] = p.saturation / p.knee;
        bank.loss[ch] = p.loss;
        bank.circuits[ch].prepare (rate, ModuleSpike::Variant::play3Outer, ModuleSpike::Topology::shunt, p);
        if (config.mode == Mode::transformer)
            continue;
        const auto design = designFor (TubeVoicing::decode (config.tube), parts[ch].followerCurrent);
        bank.unitVolts[ch] = ModuleSpike::transformerUnitVolts (p);
        // Midband load: the primary winding plus the referred load (C's branch open).
        bank.tubeGain[ch] = ModuleSpike::CathodeFollower<ModuleSpike::ResistiveLoad>::midbandGain (design,
            p.loss * ModuleSpike::TransformerCircuit::impedanceBase + p.loadOhms);
        // The iron's current flows through the tube's resistance as well as the winding.
        bank.loss[ch] += ModuleSpike::CathodeFollower<ModuleSpike::MagneticLoad>::idleOhms (design) / ModuleSpike::TransformerCircuit::impedanceBase;
        if (config.mode == Mode::tubeAndTransformer)
            bank.joint[ch].prepare (rate, design, p);
        else
            bank.tubeOnly[ch].prepare (rate, design, p);
    }
}
double VtbTransformerCore::render (Bank& bank, std::size_t channel, double x, double drive, double tubeScale) noexcept
{
    // x is the driven signal in C's normalized units; volts at the primary are x * unitVolts.
    // tubeScale is the tube's drive relative to the transformer's (1 when equal).
    switch (bank.config.mode)
    {
        case Mode::tubeAndTransformer:
            return bank.joint[channel].process (x * bank.unitVolts[channel], tubeScale) / (bank.unitVolts[channel] * drive * bank.tubeGain[channel]);
        case Mode::tube:
            return bank.tubeOnly[channel].process (x * bank.unitVolts[channel], tubeScale) / (bank.unitVolts[channel] * drive * bank.tubeGain[channel]);
        case Mode::transformer:
        default:
            return bank.circuits[channel].process (x) / drive;
    }
}
void VtbTransformerCore::observe (const Bank& bank, std::size_t channel, double output, double drive, double tubeScale) noexcept
{
    auto& w = working[channel];
    const auto tube = [this, &w, tubeScale] (const auto& stage)
    {
        w.swing = std::max (w.swing, stage.swing (tubeScale));
        w.swingLevel = std::max (w.swingLevel * levelDecay, stage.swing (tubeScale));
        w.current = std::max (w.current, stage.currentSwing());
    };
    if (bank.config.mode == Mode::tube)
    {
        tube (bank.tubeOnly[channel]);
        return;
    }
    const auto joint = bank.config.mode == Mode::tubeAndTransformer;
    if (joint) tube (bank.joint[channel]);
    w.core = std::max (w.core, joint ? bank.joint[channel].getLoad().coreDrive() : bank.circuits[channel].coreDrive());
    w.level = std::max (w.level * levelDecay, std::abs (output) * drive * (joint ? bank.tubeGain[channel] : 1.0));
}
VtbTransformerCore::Distortion VtbTransformerCore::takeDistortion (int channel) noexcept
{
    const auto ch = static_cast<std::size_t> (channel);
    const auto& bank = banks[currentBank];
    auto& w = working[ch];
    return { Saturation::follower (std::exchange (w.swing, 0.0), std::exchange (w.current, 0.0), w.swingLevel),
        Saturation::iron (std::exchange (w.core, 0.0), w.level, bank.knee[ch], bank.slope[ch], bank.loss[ch]) };
}
void VtbTransformerCore::reset() noexcept
{
    working = {};
    for (auto& bank : banks)
    {
        for (auto& circuit : bank.circuits) circuit.reset();
        for (auto& stage : bank.joint) stage.reset();
        for (auto& stage : bank.tubeOnly) stage.reset();
    }
    fading = started = false;
    warmRemaining = restRemaining = 0;
    inputPower = outputPower = 0.0;
    matchGain = 1.0;
}
void VtbTransformerCore::prepare (double internalRate, ModuleSpike::TransformerParameters calibration, double extraDriveDb,
    TransformerVoicing::Values voicing, bool levelMatch, Tube tube)
{
    rate = internalRate;
    base = calibration;
    // Built here, never when a tube is switched in on the audio thread.
    ModuleSpike::rca12bh7aTable();
    for (const auto dc : { false, true })
    {
        followerGridClamp (1, dc);
        followerGridClamp (2, dc);
    }
    requested = {};
    requested.channels = partsKey;
    requested.transformer = TransformerVoicing::encode (voicing);
    setTube (tube);
    currentBank = 0;
    configureBank (banks[0], requested);
    configureBank (banks[1], requested);
    safety.reset();
    reset();
    warmSamples = juce::roundToInt (rate * TransformerSettings::voicingWarmSeconds);
    restSamples = juce::roundToInt (rate * TransformerSettings::voicingRestSeconds);
    lookEvery = Saturation::stride (rate);
    levelDecay = Saturation::levelDecay (rate / lookEvery);
    matchRequested = levelMatch;
    powerCoefficient = std::exp (-1.0 / (rate * TransformerSettings::matchWindowSeconds));
    gainCoefficient = std::exp (-1.0 / (rate * TransformerSettings::matchGainSeconds));
    maximumMatchGain = juce::Decibels::decibelsToGain (TransformerSettings::matchMaximumDb);
    driveGain.reset (rate, TransformerSettings::amountRampSeconds);
    voicingFade.reset (rate, TransformerSettings::voicingFadeSeconds);
    voicingFade.setCurrentAndTargetValue (0.0f);
    driveGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (base.driveDb + extraDriveDb));
    ironDriveGain.reset (rate, TransformerSettings::ironDriveRampSeconds);
    ironDriveGain.setCurrentAndTargetValue (1.0);
    appliedIronDrive = 1.0;
    tubeDriveGain.reset (rate, TransformerSettings::amountRampSeconds);
    tubeDriveGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (base.driveDb + tube.tubeExtraDriveDb));
}
void VtbTransformerCore::setExtraDriveDb (double extraDriveDb) noexcept
{
    driveGain.setTargetValue (juce::Decibels::decibelsToGain (base.driveDb + extraDriveDb));
}
void VtbTransformerCore::setIronDriveDb (double ironDriveDb, bool immediately) noexcept
{
    const auto gain = juce::Decibels::decibelsToGain (ironDriveDb);
    if (immediately) ironDriveGain.setCurrentAndTargetValue (gain);
    else ironDriveGain.setTargetValue (gain);
}
void VtbTransformerCore::setChannels (std::array<ChannelParts, 2> channelParts, std::uint64_t key) noexcept
{
    // Applied by the next bank configuration (warmed crossfade), like a voicing.
    parts = channelParts;
    partsKey = key;
    requested.channels = key;
}
void VtbTransformerCore::setVoicing (TransformerVoicing::Values voicing, bool levelMatch) noexcept
{
    requested.transformer = TransformerVoicing::encode (voicing);
    matchRequested = levelMatch;
}
void VtbTransformerCore::setTube (Tube tube) noexcept
{
    requested.tube = TubeVoicing::encode (tube.voicing);
    tubeDriveGain.setTargetValue (juce::Decibels::decibelsToGain (base.driveDb + tube.tubeExtraDriveDb));
    if (tube.tubeIn || tube.transformerIn)
        requested.mode = ! tube.tubeIn ? Mode::transformer : tube.transformerIn ? Mode::tubeAndTransformer : Mode::tube;
}
void VtbTransformerCore::processFrame (std::array<double, 2>& frame, int channels) noexcept
{
    const auto ironDrive = ironDriveGain.getNextValue();
    if (std::abs (ironDrive - appliedIronDrive) > 0.0)
    {
        // The tube's charge follows the iron's drive: kept as it was, a drop would leave
        // it far too large for the signal and cut the tube off (docs/TubeStage.md).
        const auto ratio = ironDrive / appliedIronDrive;
        for (auto& bank : banks)
        {
            for (auto& stage : bank.joint) stage.scaleCharge (ratio);
            for (auto& stage : bank.tubeOnly) stage.scaleCharge (ratio);
        }
        appliedIronDrive = ironDrive;
    }
    const auto drive = driveGain.getNextValue() * ironDrive;
    const auto tubeScale = tubeDriveGain.getNextValue() / drive;
    // A history reset (bypass, transport) applies a pending voicing directly.
    if (! started && requested != banks[currentBank].config)
        configureBank (banks[currentBank], requested);
    started = true;
    if (restRemaining > 0) --restRemaining;
    if (! isVoicingTransitioning() && restRemaining == 0 && requested != banks[currentBank].config)
    {
        configureBank (banks[1 - currentBank], requested);
        warmRemaining = warmSamples;
    }
    const auto blend = fading ? voicingFade.getNextValue() : 0.0f;
    double frameInputPower = 0.0, frameOutputPower = 0.0;
    const auto looking = --untilLook <= 0;
    if (looking) untilLook = lookEvery;
    for (int channel = 0; channel < channels; ++channel)
    {
        const auto ch = static_cast<std::size_t> (channel);
        const auto original = frame[ch];
        const auto x = safety.process (original) * drive;
        auto output = render (banks[currentBank], ch, x, drive, tubeScale);
        if (looking) observe (banks[currentBank], ch, output, drive, tubeScale);
        if (isVoicingTransitioning())
        {
            const auto other = render (banks[1 - currentBank], ch, x, drive, tubeScale);
            output += blend * (other - output);
        }
        frameInputPower += original * original;
        frameOutputPower += output * output;
        frame[ch] = output;
    }
    if (warmRemaining > 0 && --warmRemaining == 0)
    {
        voicingFade.setCurrentAndTargetValue (0.0f);
        voicingFade.setTargetValue (1.0f);
        fading = true;
    }
    if (fading && ! voicingFade.isSmoothing())
    {
        currentBank = 1 - currentBank;
        fading = false;
        restRemaining = restSamples;
    }
    if (matchRequested || std::abs (matchGain - 1.0) > 1.0e-9)
    {
        inputPower = powerCoefficient * inputPower + (1.0 - powerCoefficient) * frameInputPower / channels;
        outputPower = powerCoefficient * outputPower + (1.0 - powerCoefficient) * frameOutputPower / channels;
        const auto target = matchRequested && inputPower > TransformerSettings::matchSilencePower && outputPower > TransformerSettings::matchSilencePower
            ? juce::jlimit (1.0 / maximumMatchGain, maximumMatchGain, std::sqrt (inputPower / outputPower)) : 1.0;
        matchGain = target + gainCoefficient * (matchGain - target);
        if (! matchRequested && std::abs (matchGain - 1.0) < 1.0e-9) matchGain = 1.0;
        for (int channel = 0; channel < channels; ++channel)
            frame[static_cast<std::size_t> (channel)] *= matchGain;
    }
}
