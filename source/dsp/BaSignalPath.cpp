#include "BaSignalPath.h"

void BaSignalPath::prepare (double sampleRate, int maximumBlockSize,
    const CompressorParameters::Values& compressorValues, const BaParameters::Values& values, int oversamplingChoice)
{
    chunkCapacity = juce::jmax (1, maximumBlockSize);
    dry.setSize (2, chunkCapacity);
    factor = OversamplingChoice::factorFor (oversamplingChoice, sampleRate);
    MagneticAudio::prepareLiveFilters (filters, factor, sampleRate);
    latency = juce::roundToInt (filters.getLatencyInSamples());
    jassert (latency <= MagneticAudio::maximumLatency && std::abs (filters.getLatencyInSamples() - latency) < 1.0e-10);
    const auto internalRate = sampleRate * factor;
    scratch.setSize (2, MagneticAudio::capacity);
    compressorBlock.setSize (2, MagneticAudio::capacity * factor);
    // The compressor runs at the internal rate; its time constants and sidechain
    // filters follow the rate it is prepared with.
    compressor.setGainElement (gainElement (values));
    compressor.prepare (internalRate, compressorValues);
    compressor.setDetector (detector (values));
    compressor.setHeadroomDriveDb (BaParameters::headroomDriveDb (values.headroomDb), true);
    setUnit (values);
    air.prepare (internalRate);
    air.configure (airSettings (values));
    air.setMix (values.airPercent, true);
    inputTransformer.prepare (internalRate, ModuleSpike::vtb9046LineInputC(), BaParameters::headroomDriveDb (values.headroomDb),
        values.inputTransformerVoicing, values.inputVoicingLevelMatch);
    outputTransformer.prepare (internalRate, ModuleSpike::vtb1148OutputC(),
        VtbOutputTransformer::driveDbFor (values.transformerAmountPercent) + BaParameters::headroomDriveDb (values.headroomDb), values.transformerVoicing,
        values.voicingLevelMatch || values.tubeVoicingLevelMatch, outputStage (values));
    setDrives (values, true);
    midSide.reset (sampleRate, 0.02);
    midSide.setCurrentAndTargetValue (CompressorParameters::isMidSide (compressorValues.channelMode) ? 1.0 : 0.0);
    angleHistory.fill (midSide.getCurrentValue() * juce::MathConstants<double>::pi / 4);
    angleWrite = 0;
    outputActive.reset (sampleRate, TransformerSettings::bypassRampSeconds);
    outputActive.setCurrentAndTargetValue (outputEngaged (values) ? 1.0f : 0.0f);
    outputWasProcessing = false;
    inputActive.reset (sampleRate, TransformerSettings::bypassRampSeconds);
    inputActive.setCurrentAndTargetValue (values.inputTransformerOut ? 0.0f : 1.0f);
    inputWasProcessing = false;
    dryDelay.prepare (latency);
    levelDecay = Saturation::levelDecay (sampleRate);
    wetLevel = dryLevel = {};
    lfm.prepare (sampleRate, values.lfmHz);
    inputGain.reset (sampleRate, BaParameters::gainRampSeconds);
    outputGain.reset (sampleRate, BaParameters::gainRampSeconds);
    mix.reset (sampleRate, BaParameters::gainRampSeconds);
    bypass.reset (sampleRate, BaParameters::switchRampSeconds);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (values.inGainDb));
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (values.outGainDb));
    mix.setCurrentAndTargetValue (values.mixPercent * 0.01f);
    bypass.setCurrentAndTargetValue (values.bypassed ? 1.0f : 0.0f);
    for (std::size_t i = 0; i < monitor.size(); ++i)
    {
        monitor[i].reset (sampleRate, BaParameters::switchRampSeconds);
        monitor[i].setCurrentAndTargetValue (static_cast<int> (i) == values.monitor ? 1.0f : 0.0f);
    }
}

float BaSignalPath::processAnalog (juce::AudioBuffer<float>& wet, int channels) noexcept
{
    auto peakDb = 0.0f;
    for (int start = 0; start < wet.getNumSamples(); start += MagneticAudio::capacity)
    {
        const auto count = juce::jmin (MagneticAudio::capacity, wet.getNumSamples() - start);
        auto engaged = false;
        for (int n = 0; n < count; ++n)
        {
            activity[static_cast<std::size_t> (n)] = outputActive.getNextValue();
            engaged |= activity[static_cast<std::size_t> (n)] > 0.0f;
            inputActivity[static_cast<std::size_t> (n)] = inputActive.getNextValue();
            for (int channel = 0; channel < channels; ++channel)
                scratch.setSample (channel, n, wet.getSample (channel, start + n));
            // M/S: channel 1 carries Mid and channel 2 Side through every stage. A
            // rotation by up to 45 degrees, scaled so a mono signal keeps its level:
            // at 45 degrees M = (L + R) / 2 and S = (R - L) / 2. Exactly L/R at 0.
            const auto angle = angleHistory[(angleWrite + static_cast<std::size_t> (n)) % angleHistory.size()]
                = midSide.getNextValue() * juce::MathConstants<double>::pi / 4;
            if (channels == 2 && angle > 0)
            {
                const auto c = std::cos (angle), s = std::sin (angle), k = 1.0 / (c + s);
                const auto l = scratch.getSample (0, n), r = scratch.getSample (1, n);
                scratch.setSample (0, n, k * (c * l + s * r));
                scratch.setSample (1, n, k * (c * r - s * l));
            }
        }
        auto base = juce::dsp::AudioBlock<double> (scratch).getSubsetChannelBlock (0, static_cast<std::size_t> (channels)).getSubBlock (0, static_cast<std::size_t> (count));
        auto high = filters.processSamplesUp (base);
        const auto highCount = static_cast<int> (high.getNumSamples());
        std::array<double, 2> frame {};
        for (int n = 0; n < highCount; ++n)
        {
            for (int channel = 0; channel < channels; ++channel)
                frame[static_cast<std::size_t> (channel)] = high.getSample (channel, n);
            const auto inputAmount = inputActivity[static_cast<std::size_t> (n / factor)];
            if (inputAmount <= 0.0f)
            {
                // Input XFRM Out: the iron stops sample-exactly and restarts clean.
                inputTransformer.skip (1);
                if (inputWasProcessing) inputTransformer.reset();
                inputWasProcessing = false;
            }
            else
            {
                inputWasProcessing = true;
                const auto original = frame;
                inputTransformer.processFrame (frame, channels);
                if (inputAmount < 1.0f)
                    for (int channel = 0; channel < channels; ++channel)
                    {
                        const auto ch = static_cast<std::size_t> (channel);
                        frame[ch] = original[ch] + inputAmount * (frame[ch] - original[ch]);
                    }
            }
            for (int channel = 0; channel < channels; ++channel)
                compressorBlock.setSample (channel, n, static_cast<float> (frame[static_cast<std::size_t> (channel)]));
        }
        // Non-owning view of preallocated storage (no heap allocation).
        juce::AudioBuffer<float> view (compressorBlock.getArrayOfWritePointers(), channels, 0, highCount);
        peakDb = juce::jmax (peakDb, compressor.process (view, channels));
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto i = static_cast<std::size_t> (ch);
            channelPeaks[i] = juce::jmax (channelPeaks[i], compressor.getBlockPeakDb (ch));
            sidechainPeaks[i] = juce::jmax (sidechainPeaks[i], compressor.getBlockSidechainPeak (ch));
        }
        // AIR: after the 5751 (inside the compressor's element), before the output stage.
        air.process (view, channels);
        for (int n = 0; n < highCount; ++n)
        {
            const auto amount = activity[static_cast<std::size_t> (n / factor)];
            for (int channel = 0; channel < channels; ++channel)
                frame[static_cast<std::size_t> (channel)] = compressorBlock.getSample (channel, n);
            if (! engaged || amount <= 0.0f)
            {
                // Output stage bypassed (Output Tube and Output XFRM both out): its work stops sample-exactly.
                outputTransformer.skip (1);
                if (outputWasProcessing) outputTransformer.reset();
                outputWasProcessing = false;
            }
            else
            {
                outputWasProcessing = true;
                const auto original = frame;
                outputTransformer.processFrame (frame, channels);
                if (amount < 1.0f)
                    for (int channel = 0; channel < channels; ++channel)
                    {
                        const auto ch = static_cast<std::size_t> (channel);
                        frame[ch] = original[ch] + amount * (frame[ch] - original[ch]);
                    }
            }
            for (int channel = 0; channel < channels; ++channel)
                high.setSample (channel, n, frame[static_cast<std::size_t> (channel)]);
        }
        filters.processSamplesDown (base);
        // Back to L/R: the inverse rotation, with the angle this sample was encoded with
        // (the region delays the audio by `latency` samples).
        for (int n = 0; n < count && channels == 2; ++n)
            if (const auto angle = angleHistory[(angleWrite + angleHistory.size() + static_cast<std::size_t> (n) - static_cast<std::size_t> (latency)) % angleHistory.size()]; angle > 0)
            {
                const auto c = std::cos (angle), s = std::sin (angle), k = 1.0 / (c + s);
                const auto m = scratch.getSample (0, n), side = scratch.getSample (1, n);
                scratch.setSample (0, n, (c * m - s * side) / k);
                scratch.setSample (1, n, (s * m + c * side) / k);
            }
        for (int channel = 0; channel < channels; ++channel)
            for (int n = 0; n < count; ++n)
                wet.setSample (channel, start + n, static_cast<float> (scratch.getSample (channel, n)));
        angleWrite = (angleWrite + static_cast<std::size_t> (count)) % angleHistory.size();
    }
    return peakDb;
}

VtbTransformerCore::Tube BaSignalPath::outputStage (const BaParameters::Values& values) noexcept
{
    // Owner decision: only the switches bypass; each Amount is drive alone.
    return { values.tubeVoicing, ! values.outputTubeOut, ! values.transformerOut,
        VtbOutputTransformer::driveDbFor (values.tubeAmountPercent) + BaParameters::headroomDriveDb (values.headroomDb)
            + BaParameters::stageDriveDb (values.tubeDrivePercent) };
}
void BaSignalPath::setDrives (const BaParameters::Values& values, bool immediately) noexcept
{
    compressor.setAmpDriveDb (BaParameters::stageDriveDb (values.tubeDrivePercent), immediately);
    const auto iron = BaParameters::stageDriveDb (values.transformerDrivePercent);
    inputTransformer.setIronDriveDb (iron, immediately);
    outputTransformer.setIronDriveDb (iron, immediately);
}
StereoCompressor::GainElement BaSignalPath::gainElement (const BaParameters::Values& values) noexcept
{
    const auto& v = values.gainTubeVoicing;
    return { ! values.gainTubeOut,
        { GainTubeVoicing::dspValue (v, GainTubeVoicing::tube) > 0.5 ? GainTube::Tube::ge6386 : GainTube::Tube::ge5670,
          GainTubeVoicing::dspValue (v, GainTubeVoicing::gridLevel),
          GainTubeVoicing::dspValue (v, GainTubeVoicing::imbalance) * 0.01 },
        ! values.ampTubeOut, unitChannels (values) };
}
AirStage::Settings BaSignalPath::airSettings (const BaParameters::Values& values) noexcept
{
    const auto& v = values.airVoicing;
    return { AirVoicing::dspValue (v, AirVoicing::airFrequency), AirVoicing::dspValue (v, AirVoicing::bloom),
        AirVoicing::dspValue (v, AirVoicing::midDip), AirVoicing::dspValue (v, AirVoicing::lowLift),
        AirVoicing::dspValue (v, AirVoicing::threshold) };
}
std::array<UnitTolerance::Channel, 2> BaSignalPath::unitChannels (const BaParameters::Values& values) noexcept
{
    const auto& v = values.unitVoicing;
    return UnitTolerance::channelsFor (juce::roundToInt (UnitVoicing::dspValue (v, UnitVoicing::unitNumber)),
        UnitVoicing::dspValue (v, UnitVoicing::amount) * 0.01);
}
void BaSignalPath::setUnit (const BaParameters::Values& values) noexcept
{
    // Each transformer core's channels (the compressor's come with the gain element).
    const auto& v = values.unitVoicing;
    const auto amountStep = juce::roundToInt (UnitVoicing::dspValue (v, UnitVoicing::amount));
    const auto key = amountStep == 0 ? std::uint64_t { 0 }
        : (static_cast<std::uint64_t> (juce::roundToInt (UnitVoicing::dspValue (v, UnitVoicing::unitNumber))) << 8) | static_cast<std::uint64_t> (amountStep);
    const auto channels = unitChannels (values);
    std::array<VtbTransformerCore::ChannelParts, 2> input, output;
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        input[ch] = { channels[ch].inputFlux, channels[ch].inputLoss, 1.0 };
        output[ch] = { channels[ch].outputFlux, channels[ch].outputLoss, channels[ch].followerCurrent };
    }
    inputTransformer.setChannels (input, key);
    outputTransformer.setChannels (output, key);
}
StereoCompressor::Detector BaSignalPath::detector (const BaParameters::Values& values) noexcept
{
    const auto& v = values.detectorVoicing;
    return { DetectorVoicing::dspValue (v, DetectorVoicing::detector) < 0.5, DetectorVoicing::dspValue (v, DetectorVoicing::sidechainGain) };
}
bool BaSignalPath::outputEngaged (const BaParameters::Values& values) noexcept
{
    // The output stage is bypassed when both parts are out.
    const auto stage = outputStage (values);
    return stage.tubeIn || stage.transformerIn;
}
float BaSignalPath::crossfade (float dryValue, float wet, float amount) noexcept
{
    if (amount <= 0.0f)
        return dryValue;
    if (amount >= 1.0f)
        return wet;
    return dryValue * (1.0f - amount) + wet * amount;
}

std::array<float, 2> BaSignalPath::channelLevels (const std::array<float*, 2>& audio, int channels, int samples, bool midSide) noexcept
{
    if (channels < 2)
        return { PeakAccumulator::findPeak (audio[0], samples), PeakAccumulator::findPeak (audio[0], samples) };
    if (! midSide)
        return { PeakAccumulator::findPeak (audio[0], samples), PeakAccumulator::findPeak (audio[1], samples) };
    std::array<float, 2> peaks {};
    for (int n = 0; n < samples; ++n)
    {
        peaks[0] = std::max (peaks[0], std::abs (audio[0][n] + audio[1][n]) * 0.5f);
        peaks[1] = std::max (peaks[1], std::abs (audio[1][n] - audio[0][n]) * 0.5f);
    }
    return peaks;
}

void BaSignalPath::publishSaturation (LevelMeterPeaks* meters, int channels, bool bypassed) noexcept
{
    for (int ch = 0; ch < channels; ++ch)
    {
        const auto input = inputTransformer.takeDistortion (ch), output = outputTransformer.takeDistortion (ch);
        const auto tubes = compressor.takeDistortion (ch);
        const auto airTube = air.takeDistortion (ch);
        if (meters == nullptr || bypassed) continue;
        // The two irons make the same harmonics, which add up; the other stages' differ.
        // As much of it as Mix lets through.
        auto sum = 0.0;
        for (const auto percent : { input.iron + output.iron, tubes.gainTube, tubes.amplifier, airTube, output.tube }) sum += percent * percent;
        const auto i = static_cast<std::size_t> (ch);
        const auto percent = static_cast<float> (std::sqrt (sum) * Saturation::share (static_cast<double> (mix.getCurrentValue()), wetLevel[i], dryLevel[i]));
        PeakAccumulator::publish (meters->saturation[static_cast<std::size_t> (ch)], percent);
        if (channels < 2) PeakAccumulator::publish (meters->saturation[1], percent);
    }
}

float BaSignalPath::process (juce::AudioBuffer<float>& buffer, int channels,
    const CompressorParameters::Values& compressorValues, const BaParameters::Values& values,
    LevelMeterPeaks* meters, LevelHistory* history) noexcept
{
    compressor.setParameters (compressorValues);
    midSide.setTargetValue (CompressorParameters::isMidSide (compressorValues.channelMode) ? 1.0 : 0.0);
    compressor.setGainElement (gainElement (values));
    setUnit (values);
    air.configure (airSettings (values));
    air.setMix (values.airPercent);
    compressor.setDetector (detector (values));
    compressor.setHeadroomDriveDb (BaParameters::headroomDriveDb (values.headroomDb));
    setDrives (values, false);
    outputTransformer.setExtraDriveDb (VtbOutputTransformer::driveDbFor (values.transformerAmountPercent) + BaParameters::headroomDriveDb (values.headroomDb));
    inputTransformer.setExtraDriveDb (BaParameters::headroomDriveDb (values.headroomDb));
    outputTransformer.setVoicing (values.transformerVoicing, values.voicingLevelMatch || values.tubeVoicingLevelMatch);
    outputTransformer.setTube (outputStage (values));
    outputActive.setTargetValue (outputEngaged (values) ? 1.0f : 0.0f);
    inputTransformer.setVoicing (values.inputTransformerVoicing, values.inputVoicingLevelMatch);
    inputActive.setTargetValue (values.inputTransformerOut ? 0.0f : 1.0f);
    inputGain.setTargetValue (juce::Decibels::decibelsToGain (values.inGainDb));
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (values.outGainDb));
    mix.setTargetValue (values.mixPercent * 0.01f);
    bypass.setTargetValue (values.bypassed ? 1.0f : 0.0f);
    lfm.setCutoff (values.lfmHz);
    for (std::size_t i = 0; i < monitor.size(); ++i)
        monitor[i].setTargetValue (static_cast<int> (i) == values.monitor ? 1.0f : 0.0f);

    auto peakDb = 0.0f;
    channelPeaks = sidechainPeaks = {};
    // Held across a few cycles of bass: a block can be shorter than one.
    const auto fall = std::pow (levelDecay, buffer.getNumSamples());
    for (auto* levels : { &wetLevel, &dryLevel })
        for (auto& level : *levels) level *= fall;
    std::array<float, 2> inputPeaks {}, outputPeaks {};
    LevelHistory::Moment moment;
    const auto asMidSide = CompressorParameters::isMidSide (compressorValues.channelMode);
    const auto raise = [] (std::array<float, 2>& highest, const std::array<float, 2>& now)
    {
        for (std::size_t ch = 0; ch < 2; ++ch) highest[ch] = juce::jmax (highest[ch], now[ch]);
    };
    for (int start = 0; start < buffer.getNumSamples(); start += chunkCapacity)
    {
        const auto samples = juce::jmin (chunkCapacity, buffer.getNumSamples() - start);
        std::array<float*, 2> pointers {};
        for (int channel = 0; channel < channels; ++channel)
        {
            dry.copyFrom (channel, 0, buffer, channel, start, samples);
            pointers[static_cast<std::size_t> (channel)] = buffer.getWritePointer (channel, start);
        }
        // JUCE uses its inline channel-pointer storage for this non-owning mono/
        // stereo view (no heap allocation). Dry storage was allocated in prepare.
        juce::AudioBuffer<float> wet (pointers.data(), channels, samples);
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto gain = inputGain.getNextValue();
            for (int channel = 0; channel < channels; ++channel)
                pointers[static_cast<std::size_t> (channel)][sample] *= gain;
        }
        if (meters != nullptr)
            for (int channel = 0; channel < channels; ++channel)
                inputPeaks[static_cast<std::size_t> (channel)] = juce::jmax (inputPeaks[static_cast<std::size_t> (channel)],
                    PeakAccumulator::findPeak (pointers[static_cast<std::size_t> (channel)], samples));
        if (history != nullptr) raise (moment.input, channelLevels (pointers, channels, samples, asMidSide));
        peakDb = juce::jmax (peakDb, processAnalog (wet, channels));
        for (int sample = 0; sample < samples; ++sample)
        {
            // LF Mono, then Digital OUT, before Mix: the dry path is never scaled.
            auto left = pointers[0][sample];
            auto right = channels > 1 ? pointers[1][sample] : left;
            if (channels > 1)
                lfm.process (left, right);
            const auto gain = outputGain.getNextValue();
            left *= gain;
            right *= gain;
            const auto dryValues = dryDelay.process (dry.getSample (0, sample), channels > 1 ? dry.getSample (1, sample) : dry.getSample (0, sample));
            const auto dryLeft = dryValues[0];
            const auto dryRight = dryValues[1];
            const auto wetAmount = mix.getNextValue();
            if (wetAmount < 1.0f)
            {
                // Both paths' levels, as the channels the stages work on, for the lights.
                // Bounded, so one infinite sample from the host cannot stay in them.
                const auto hold = [] (std::array<double, 2>& level, float l, float r, bool ms)
                {
                    constexpr auto most = 1000.0f;
                    level[0] = std::max (level[0], static_cast<double> (std::min (most, std::abs (ms ? (l + r) * 0.5f : l))));
                    level[1] = std::max (level[1], static_cast<double> (std::min (most, std::abs (ms ? (r - l) * 0.5f : r))));
                };
                hold (wetLevel, left, right, asMidSide && channels > 1);
                hold (dryLevel, dryLeft, dryRight, asMidSide && channels > 1);
            }
            const auto bypassAmount = bypass.getNextValue();
            left = crossfade (crossfade (dryLeft, left, wetAmount), dryLeft, bypassAmount);
            right = crossfade (crossfade (dryRight, right, wetAmount), dryRight, bypassAmount);
            std::array<float, 4> weights {};
            for (std::size_t i = 0; i < weights.size(); ++i)
                weights[i] = monitor[i].getNextValue();
            if (weights[0] < 1.0f)
            {
                const auto mid = (left + right) * 0.5f;
                const auto side = channels > 1 ? (left - right) * 0.5f : 0.0f;
                // Compare the same mixed, bypass-crossfaded signal as LR
                // against the untouched input, before any monitor routing.
                const auto deltaLeft = left - dryLeft;
                const auto deltaRight = right - dryRight;
                left = weights[0] * left + weights[1] * mid + weights[2] * side + weights[3] * deltaLeft;
                right = weights[0] * right + weights[1] * mid + weights[2] * side + weights[3] * deltaRight;
            }
            pointers[0][sample] = left;
            if (channels > 1)
                pointers[1][sample] = right;
        }
        if (meters != nullptr)
            for (int channel = 0; channel < channels; ++channel)
                outputPeaks[static_cast<std::size_t> (channel)] = juce::jmax (outputPeaks[static_cast<std::size_t> (channel)],
                    PeakAccumulator::findPeak (pointers[static_cast<std::size_t> (channel)], samples));
        if (history != nullptr) raise (moment.output, channelLevels (pointers, channels, samples, asMidSide));
    }
    if (meters != nullptr)
    {
        PeakAccumulator::publish (meters->inL, inputPeaks[0]);
        PeakAccumulator::publish (meters->inR, inputPeaks[channels > 1 ? 1u : 0u]);
        PeakAccumulator::publish (meters->outL, outputPeaks[0]);
        PeakAccumulator::publish (meters->outR, outputPeaks[channels > 1 ? 1u : 0u]);
    }
    publishSaturation (meters, channels, values.bypassed);
    if (values.bypassed) channelPeaks = {};
    if (history != nullptr)
    {
        moment.reductionDb = channelPeaks;
        moment.sidechain = sidechainPeaks;
        history->add (buffer.getNumSamples(), moment);
    }
    return values.bypassed ? 0.0f : peakDb;
}
