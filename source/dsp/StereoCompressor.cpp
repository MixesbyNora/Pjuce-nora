#include "StereoCompressor.h"
#include <bit>

void StereoCompressor::prepare (double sampleRate, const CompressorParameters::Values& values) noexcept
{
    rate = sampleRate;
    for (auto& envelope : envelopes) envelope.prepare (sampleRate);
    detector.prepare (sampleRate);
    reduction = applied = {};
    compMix.reset (sampleRate, 0.02);
    compMix.setCurrentAndTargetValue (values.mixPercent * 0.01f);
    analogGain = { 1.0, 1.0 };
    for (auto& filter : sidechainFilters) filter.prepare (sampleRate);
    for (auto& eq : sidechainEqs) eq.prepare (sampleRate);
    headroomDriveDb.reset (sampleRate, 0.02);
    ampDriveDb.reset (sampleRate, 0.02);
    elementFade.reset (sampleRate, 0.02);
    // Both tubes' tables are built here, never on the audio thread.
    GainTube::curve (GainTube::Tube::ge5670);
    GainTube::curve (GainTube::Tube::ge6386);
    AmpTube::stage();
    active.configure (requested, rate);
    fading = false;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto c = values.controls (ch);
        const auto i = static_cast<std::size_t> (ch);
        engaged[i].reset (sampleRate, 0.02);
        engaged[i].setCurrentAndTargetValue (values.off[i] ? 0.0f : 1.0f);
        inputDb[i].reset (sampleRate, 0.02);
        calibrationDb[i].reset (sampleRate, 0.02);
        calibrationDb[i].setCurrentAndTargetValue (c.calibrationDb);
        makeupDb[i].reset (sampleRate, 0.02);
        feedbackAmount[i].reset (sampleRate, CompressorParameters::fbffSmoothingSeconds);
        inputDb[i].setCurrentAndTargetValue (c.inputDb);
        makeupDb[i].setCurrentAndTargetValue (c.makeupDb);
        feedbackAmount[i].setCurrentAndTargetValue ((100.0f - c.fbffPercent) * 0.01f);
    }
    setParameters (values);
}

void StereoCompressor::setParameters (const CompressorParameters::Values& values) noexcept
{
    // A channel whose compression is off also leaves the link: the other one then
    // compresses on its own signal alone.
    link = values.off[0] || values.off[1] ? 0.0 : CompressorParameters::linkAmount (values.channelMode, values.stereoLinkPercent);
    detector.setLink (link);
    compMix.setTargetValue (values.mixPercent * 0.01f);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto c = values.controls (ch);
        const auto i = static_cast<std::size_t> (ch);
        engaged[i].setTargetValue (values.off[i] ? 0.0f : 1.0f);
        inputDb[i].setTargetValue (c.inputDb);
        calibrationDb[i].setTargetValue (c.calibrationDb);
        makeupDb[i].setTargetValue (c.makeupDb);
        feedbackAmount[i].setTargetValue ((100.0f - c.fbffPercent) * 0.01f);
        const auto bias = CompressorParameters::sidechainBias (c.dcThreshold);
        const auto thresholdDb = static_cast<double> (c.thresholdDb) + bias.thresholdShiftDb;
        biasGainDb[i] = bias.gainDb;
        gainComputers[i].setThresholdDb (static_cast<float> (thresholdDb));
        gainComputers[i].setShape (bias.ratio, bias.kneeDb);
        envelopes[i].setTimes (c.attackMs, c.releaseMs);
        envelopes[i].setReleaseMod (values.releaseModPercent * 0.01f);
        const auto user = c.scFilterMode == SidechainEq::userMode;
        if (user && ! userEq[i]) sidechainEqs[i].restart(); // As a fixed mode's filters are.
        userEq[i] = user;
        if (user) sidechainEqs[i].set (values.eq[i]);
        sidechainFilters[i].setMode (user ? SidechainFilterSettings::defaultMode : c.scFilterMode);
        analogSettings[i] = { thresholdDb, c.attackMs, c.releaseMs, values.releaseModPercent * 0.01, sidechainGainDb + biasGainDb[i] };
        detector.configure (ch, analogSettings[i]);
    }
}

void StereoCompressor::setDetector (Detector d) noexcept
{
    if (d.analog != analog)
    {
        // Carry each channel's present gain reduction across: the control voltage that
        // gives it, or the envelope's state.
        const auto& tube = GainTube::curve (requested.settings.tube);
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto i = static_cast<std::size_t> (ch);
            if (d.analog)
            {
                detector.reset (ch, tube.quiescentGrid() - tube.biasFor (reduction[i]));
                analogGain[i] = std::pow (10.0, -static_cast<double> (reduction[i]) / 20.0);
            }
            else envelopes[i].setGainReductionDb (reduction[i]);
        }
        analog = d.analog;
    }
    if (std::abs (d.sidechainGainDb - sidechainGainDb) > 1.0e-9)
    {
        sidechainGainDb = d.sidechainGainDb;
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto i = static_cast<std::size_t> (ch);
            analogSettings[i].sidechainGainDb = sidechainGainDb + biasGainDb[i];
            detector.configure (ch, analogSettings[i]);
        }
    }
}

void StereoCompressor::continueFrom (const StereoCompressor& other) noexcept
{
    // The detector in use comes along too: if the settings have changed since, the
    // next setDetector carries the reduction across as for any switch.
    analog = other.analog;
    reduction = other.reduction;
    applied = other.applied;
    analogGain = other.analogGain;
    detector.continueFrom (other.detector);
    for (std::size_t ch = 0; ch < envelopes.size(); ++ch)
        envelopes[ch].setGainReductionDb (other.envelopes[ch].getGainReductionDb());
}

void StereoCompressor::Element::configure (GainElement element, double sampleRate) noexcept
{
    settings = element;
    for (std::size_t ch = 0; ch < cells.size(); ++ch)
    {
        auto own = element.settings;
        own.gridOffset = element.channels[ch].gainTubeGrid;
        own.currentScale = element.channels[ch].gainTubeCurrent;
        own.imbalance += element.channels[ch].gainTubeImbalance;
        cells[ch].configure (own);
    }
    for (auto& grid : grids)
        grid.prepare (sampleRate);
}

void StereoCompressor::setGainElement (GainElement element) noexcept
{
    requested = element;
}

void StereoCompressor::setHeadroomDriveDb (double driveDb, bool immediately) noexcept
{
    if (immediately) headroomDriveDb.setCurrentAndTargetValue (driveDb);
    else headroomDriveDb.setTargetValue (driveDb);
}

void StereoCompressor::setAmpDriveDb (double driveDb, bool immediately) noexcept
{
    if (immediately) ampDriveDb.setCurrentAndTargetValue (driveDb);
    else ampDriveDb.setTargetValue (driveDb);
}

float StereoCompressor::process (juce::AudioBuffer<float>& buffer, int numInputChannels) noexcept
{
    const auto numChannels = juce::jmin (numInputChannels, buffer.getNumChannels(), 2);
    auto* const* channels = buffer.getArrayOfWritePointers();
    auto blockPeakDb = 0.0f;
    blockPeaks = sidechainPeaks = {};

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        std::array<float, 2> detection {};
        std::array<double, 2> sidechain {}, clean {};

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto ch = static_cast<std::size_t> (channel);
            clean[ch] = static_cast<double> (channels[channel][sample]);
            const auto inputLevel = juce::Decibels::decibelsToGain (inputDb[ch].getNextValue());
            channels[channel][sample] *= inputLevel;
            // Filter only a detector copy. Off returns the original sample
            // exactly, preserving the previous float peak/log calculation.
            // Each channel drives the detector through its own parts (exactly 1 when nominal).
            detection[ch] = static_cast<float> (userEq[ch] ? sidechainEqs[ch].processSample (channels[channel][sample])
                                                           : sidechainFilters[ch].processSample (channel, channels[channel][sample]))
                * static_cast<float> (requested.channels[ch].sidechain);
            sidechain[ch] = static_cast<double> (detection[ch]);
            sidechainPeaks[ch] = juce::jmax (sidechainPeaks[ch], std::abs (detection[ch]) / inputLevel);
        }

        // Calibration moves only the level each channel's detector sees.
        const std::array calibration { calibrationDb[0].getNextValue(), calibrationDb[1].getNextValue() };
        std::array<float, 2> feedback {};
        for (int channel = 0; channel < numChannels; ++channel)
            feedback[static_cast<std::size_t> (channel)] = feedbackAmount[static_cast<std::size_t> (channel)].getNextValue();
        std::array<float, 2> reductionDb {};
        if (analog)
        {
            // FB senses the gain stage's output: the input at the previous sample's
            // gain. The diodes see the FF/FB blend of the two.
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto ch = static_cast<std::size_t> (channel);
                sidechain[ch] *= 1.0 - static_cast<double> (feedback[ch]) * (1.0 - analogGain[ch]);
            }
            for (std::size_t ch = 0; ch < 2; ++ch)
                if (std::bit_cast<std::uint32_t> (calibration[ch]) != calibrationBits[ch])
                {
                    calibrationBits[ch] = std::bit_cast<std::uint32_t> (calibration[ch]);
                    calibrationGain[ch] = std::pow (10.0, static_cast<double> (calibration[ch]) / 20.0);
                }
            const auto control = detector.process (sidechain.data(), numChannels, calibrationGain);
            const auto& tube = GainTube::curve (requested.settings.tube);
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto ch = static_cast<std::size_t> (channel);
                analogGain[ch] = tube.gainFor (control[ch]);
                reductionDb[ch] = static_cast<float> (-20.0 * std::log10 (analogGain[ch]));
            }
        }
        else
        {
            // Each channel's own curve, blended in using its previous applied
            // attenuation; then the link moves each target toward the louder one
            // (Linked: both take it, exactly the shared detector of before).
            constexpr auto detectorFloorDb = -160.0f;
            std::array<float, 2> target {};
            auto loudest = 0.0f;
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto ch = static_cast<std::size_t> (channel);
                const auto levelDb = juce::Decibels::gainToDecibels (std::abs (detection[ch]), detectorFloorDb) + calibration[ch];
                const auto detectDb = juce::jmax (detectorFloorDb, levelDb - feedback[ch] * envelopes[ch].getGainReductionDb());
                target[ch] = gainComputers[ch].getGainReductionDb (detectDb);
                loudest = juce::jmax (loudest, target[ch]);
            }
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto ch = static_cast<std::size_t> (channel);
                const auto linked = numChannels < 2 || link <= 0.0 ? target[ch]
                    : link >= 1.0 ? loudest
                    : target[ch] + static_cast<float> (link) * (loudest - target[ch]);
                reductionDb[ch] = envelopes[ch].process (linked);
            }
        }
        reduction = reductionDb;
        // OFF fades only the applied reduction: the detector keeps running as if the
        // channel were in, so switching back on lands straight on the right amount.
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto ch = static_cast<std::size_t> (channel);
            if (const auto amount = engaged[ch].getNextValue(); amount < 1.0f) reductionDb[ch] *= amount;
        }
        applied = reductionDb;
        if (numChannels < 2)
        {
            reduction[1] = reduction[0];
            applied[1] = applied[0];
            sidechainPeaks[1] = sidechainPeaks[0];
        }
        blockPeakDb = juce::jmax (blockPeakDb, reductionDb[0], reductionDb[1]);
        for (std::size_t ch = 0; ch < 2; ++ch) blockPeaks[ch] = juce::jmax (blockPeaks[ch], applied[ch]);
        std::array<float, 2> makeup {}, outputGain {};
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto ch = static_cast<std::size_t> (channel);
            makeup[ch] = makeupDb[ch].getNextValue();
            outputGain[ch] = juce::Decibels::decibelsToGain (makeup[ch] - reductionDb[ch]);
        }
        const auto headroom = headroomDriveDb.getNextValue(), ampDrive = ampDriveDb.getNextValue();
        const auto mix = static_cast<double> (compMix.getNextValue());
        if (! fading && ! (requested == active.settings))
        {
            next.configure (requested, rate);
            elementFade.setCurrentAndTargetValue (0.0f);
            elementFade.setTargetValue (1.0f);
            fading = true;
        }
        if (! fading && ! active.settings.tube && ! active.settings.amp && mix >= 1.0)
        {
            for (int channel = 0; channel < numChannels; ++channel)
                channels[channel][sample] *= outputGain[static_cast<std::size_t> (channel)];
            continue;
        }
        const auto headroomGain = std::pow (10.0, headroom / 20.0), ampGain = std::pow (10.0, ampDrive / 20.0);
        const auto looking = --untilLook <= 0;
        if (looking) untilLook = Saturation::stride (rate);
        const auto fade = fading ? static_cast<double> (elementFade.getNextValue()) : 0.0;
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto ch = static_cast<std::size_t> (channel);
            auto* work = looking ? &working[ch] : nullptr;
            const auto x = static_cast<double> (channels[channel][sample]);
            const auto makeupGain = static_cast<double> (juce::Decibels::decibelsToGain (makeup[ch]));
            auto y = active.render (ch, x, reductionDb[ch], outputGain[ch], makeupGain, headroomGain, ampGain, clean[ch], mix, work);
            if (fading)
                y += fade * (next.render (ch, x, reductionDb[ch], outputGain[ch], makeupGain, headroomGain, ampGain, clean[ch], mix, work) - y);
            channels[channel][sample] = static_cast<float> (y);
        }
        if (fading && ! elementFade.isSmoothing())
        {
            std::swap (active, next);
            fading = false;
        }
    }
    return blockPeakDb;
}
