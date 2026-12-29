#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
PluginProcessor::PluginProcessor()
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
       parameters (*this, nullptr, "PARAMETERS", createParameterLayout()),
       input (parameters.getRawParameterValue (CompressorParameters::input.id)),
       threshold (parameters.getRawParameterValue (CompressorParameters::threshold.id)),
       attack (parameters.getRawParameterValue (CompressorParameters::attack.id)),
       release (parameters.getRawParameterValue (CompressorParameters::release.id)),
       makeup (parameters.getRawParameterValue (CompressorParameters::makeup.id)),
       scFilter (parameters.getRawParameterValue (CompressorParameters::scFilterId)),
       fbff (parameters.getRawParameterValue (CompressorParameters::fbff.id)),
       baBypass (parameters.getRawParameterValue (BaParameters::bypass.id)),
       baIn (parameters.getRawParameterValue (BaParameters::inGain.id)),
       baOut (parameters.getRawParameterValue (BaParameters::outGain.id)),
       baLfm (parameters.getRawParameterValue (BaParameters::lfm.id)),
       baMix (parameters.getRawParameterValue (BaParameters::mix.id)),
       baMonitor (parameters.getRawParameterValue (BaParameters::monitorId)),
       xfrmOut (parameters.getRawParameterValue (BaParameters::xfrmOut.id)),
       xfrmAmount (parameters.getRawParameterValue (BaParameters::xfrmAmount.id)),
       inputXfrmOut (parameters.getRawParameterValue (BaParameters::inputXfrmOut.id)),
       outputTubeOut (parameters.getRawParameterValue (BaParameters::outputTubeOut.id)),
       tubeAmount (parameters.getRawParameterValue (BaParameters::tubeAmount.id)),
       calibration (parameters.getRawParameterValue (CompressorParameters::calibration.id)),
       gainTubeOut (parameters.getRawParameterValue (BaParameters::gainTubeOut.id)),
       ampTubeOut (parameters.getRawParameterValue (BaParameters::ampTubeOut.id)),
       releaseMod (parameters.getRawParameterValue (CompressorParameters::releaseMod.id)),
       headroom (parameters.getRawParameterValue (BaParameters::headroom.id)),
       input2 (parameters.getRawParameterValue (CompressorParameters::input2.id)),
       threshold2 (parameters.getRawParameterValue (CompressorParameters::threshold2.id)),
       attack2 (parameters.getRawParameterValue (CompressorParameters::attack2.id)),
       release2 (parameters.getRawParameterValue (CompressorParameters::release2.id)),
       makeup2 (parameters.getRawParameterValue (CompressorParameters::makeup2.id)),
       scFilter2 (parameters.getRawParameterValue (CompressorParameters::scFilter2Id)),
       fbff2 (parameters.getRawParameterValue (CompressorParameters::fbff2.id)),
       calibration2 (parameters.getRawParameterValue (CompressorParameters::calibration2.id)),
       dcThreshold (parameters.getRawParameterValue (CompressorParameters::dcThreshold.id)),
       dcThreshold2 (parameters.getRawParameterValue (CompressorParameters::dcThreshold2.id)),
       channelMode (parameters.getRawParameterValue (CompressorParameters::channelModeId)),
       stereoLink (parameters.getRawParameterValue (CompressorParameters::stereoLink.id)),
       controlLinked (parameters.getRawParameterValue (CompressorParameters::controlLinkId)),
       air (parameters.getRawParameterValue (BaParameters::air.id)),
       compOff { parameters.getRawParameterValue (CompressorParameters::compressionOff[0].first),
           parameters.getRawParameterValue (CompressorParameters::compressionOff[1].first) },
       compMix (parameters.getRawParameterValue (CompressorParameters::compMix.id)),
       tubeDrive (parameters.getRawParameterValue (BaParameters::tubeDrive.id)),
       xfrmDrive (parameters.getRawParameterValue (BaParameters::xfrmDrive.id))
{
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        scUser[ch] = parameters.getRawParameterValue (SidechainEq::userIds[ch]);
        for (std::size_t band = 0; band < SidechainEq::bandCount; ++band)
            for (std::size_t field = 0; field < SidechainEq::fieldIds.size(); ++field)
                if (SidechainEq::hasField (band, static_cast<SidechainEq::Field> (field)))
                    scEq[ch][band][field] = parameters.getRawParameterValue (SidechainEq::parameterId (ch, band, static_cast<SidechainEq::Field> (field)));
    }
    scEqLink = parameters.getRawParameterValue (SidechainEq::linkId);
    gainLink = std::make_unique<GainLinkController> (parameters);
    controlLink = std::make_unique<ControlLinkController> (parameters);
}

juce::AudioProcessorValueTreeState::ParameterLayout PluginProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto addCompressorFloat = [&layout] (const CompressorParameters::Specification& spec, int versionHint)
    {
        const auto decimals = spec.step < 0.1f ? 2 : spec.step < 1.0f ? 1 : 0;
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { spec.id, versionHint }, spec.name,
            juce::NormalisableRange<float> { spec.minimum, spec.maximum, spec.step },
            spec.defaultValue, juce::AudioParameterFloatAttributes().withLabel (spec.unit)
                .withStringFromValueFunction ([decimals] (float value, int)
                {
                    if (std::abs (value) < 0.5f * std::pow (10.0f, -static_cast<float> (decimals)))
                        value = 0.0f; // Avoid a display-only "-0.00" after normalized round-trips.
                    return juce::String (value, decimals);
                })));
    };
    for (const auto& spec : CompressorParameters::specifications)
        addCompressorFloat (spec, 1);
    juce::StringArray filterChoices;
    for (const auto& mode : SidechainFilterSettings::modes)
        filterChoices.add (mode.name);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { CompressorParameters::scFilterId, 1 }, "SC Filter",
        filterChoices, SidechainFilterSettings::defaultMode));
    BaParameters::appendLayout (layout);
    const auto blendAttributes = juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float value, int)
            {
                const auto tenths = juce::roundToInt (value * 10.0f);
                if (tenths == 0)
                    return juce::String ("FB");
                if (tenths == 500)
                    return juce::String ("50/50");
                if (tenths == 1000)
                    return juce::String ("FF");
                return juce::String (value, tenths % 10 == 0 ? 0 : 1) + "% FF";
            })
            .withValueFromStringFunction ([] (const juce::String& text)
            {
                const auto trimmed = text.trim();
                if (trimmed.equalsIgnoreCase ("FB"))
                    return 0.0f;
                if (trimmed.equalsIgnoreCase ("FF"))
                    return 100.0f;
                if (trimmed == "50/50")
                    return 50.0f;
                return trimmed.getFloatValue();
            });
    const auto addBlend = [&layout, &blendAttributes] (const CompressorParameters::Specification& blend, int versionHint)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { blend.id, versionHint }, blend.name,
            juce::NormalisableRange<float> { blend.minimum, blend.maximum, blend.step },
            blend.defaultValue, blendAttributes));
    };
    addBlend (CompressorParameters::fbff, 2);
    // New AU version hints and appending preserve existing host ordering.
    const auto inOutAttributes = juce::AudioParameterBoolAttributes()
        .withStringFromValueFunction ([] (bool value, int) { return juce::String (value ? "Out" : "In"); })
        .withValueFromStringFunction ([] (const juce::String& text)
        {
            return text.trim().equalsIgnoreCase ("Out") || text.getIntValue() != 0;
        });
    const auto& out = BaParameters::xfrmOut;
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { out.id, 3 }, out.name, out.initial, inOutAttributes));
    const auto addAmount = [&layout] (const BaParameters::FloatSpecification& amount, int versionHint)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { amount.id, versionHint }, amount.name,
            juce::NormalisableRange<float> { amount.minimum, amount.maximum, amount.step }, amount.initial,
            juce::AudioParameterFloatAttributes().withLabel (amount.unit)
                .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); })
                .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); })));
    };
    addAmount (BaParameters::xfrmAmount, 3);
    const auto& inputOut = BaParameters::inputXfrmOut;
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { inputOut.id, 5 }, inputOut.name, inputOut.initial, inOutAttributes));
    const auto& tubeOut = BaParameters::outputTubeOut;
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { tubeOut.id, 6 }, tubeOut.name, tubeOut.initial, inOutAttributes));
    addAmount (BaParameters::tubeAmount, 7);
    const auto addCalibration = [&layout] (const CompressorParameters::Specification& cal, int versionHint)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { cal.id, versionHint }, cal.name,
            juce::NormalisableRange<float> { cal.minimum, cal.maximum, cal.step }, cal.defaultValue,
            juce::AudioParameterFloatAttributes().withLabel (cal.unit)
                .withStringFromValueFunction ([] (float value, int) { return (value > 0.05f ? "+" : "") + juce::String (std::abs (value) < 0.05f ? 0.0f : value, 1); })
                .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); })));
    };
    addCalibration (CompressorParameters::calibration, 8);
    const auto& gainOut = BaParameters::gainTubeOut;
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { gainOut.id, 8 }, gainOut.name, gainOut.initial, inOutAttributes));
    const auto& ampOut = BaParameters::ampTubeOut;
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ampOut.id, 9 }, ampOut.name, ampOut.initial, inOutAttributes));
    const auto& mod = CompressorParameters::releaseMod;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { mod.id, 10 }, mod.name,
        juce::NormalisableRange<float> { mod.minimum, mod.maximum, mod.step }, mod.defaultValue,
        juce::AudioParameterFloatAttributes().withLabel (mod.unit)
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); })
            .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); })));
    const auto& room = BaParameters::headroom;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { room.id, 11 }, room.name,
        juce::NormalisableRange<float> { room.minimum, room.maximum, room.step }, room.initial,
        juce::AudioParameterFloatAttributes().withLabel (room.unit)
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); })
            .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); })));
    // Channel mode (docs/ChannelMode.md): channel 2's own controls, the mode, Stereo
    // Link and the control link, appended with version hint 12.
    for (const auto& spec : { CompressorParameters::input2, CompressorParameters::threshold2, CompressorParameters::attack2,
             CompressorParameters::release2, CompressorParameters::makeup2 })
        addCompressorFloat (spec, 12);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { CompressorParameters::scFilter2Id, 12 }, "SC Filter 2",
        filterChoices, SidechainFilterSettings::defaultMode));
    addBlend (CompressorParameters::fbff2, 12);
    juce::StringArray modes;
    for (const auto* mode : CompressorParameters::channelModes)
        modes.add (mode);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { CompressorParameters::channelModeId, 12 }, "Channel Mode", modes, 0));
    const auto& linkSpec = CompressorParameters::stereoLink;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { linkSpec.id, 12 }, linkSpec.name,
        juce::NormalisableRange<float> { linkSpec.minimum, linkSpec.maximum, linkSpec.step }, linkSpec.defaultValue,
        juce::AudioParameterFloatAttributes().withLabel (linkSpec.unit)
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); })
            .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); })));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { CompressorParameters::controlLinkId, 12 }, "Control Link", true,
        juce::AudioParameterBoolAttributes()
            .withStringFromValueFunction ([] (bool value, int) { return juce::String (value ? "Linked" : "Unlinked"); })
            .withValueFromStringFunction ([] (const juce::String& text)
            {
                return text.trim().equalsIgnoreCase ("Linked") || text.getIntValue() != 0;
            })));
    // AIR (docs/Air.md), appended with version hint 13.
    addAmount (BaParameters::air, 13);
    // Channel 2's Calibration, appended with version hint 14.
    addCalibration (CompressorParameters::calibration2, 14);
    // Each channel's compression switch and Comp Mix, appended with version hint 15.
    for (const auto& [id, name] : CompressorParameters::compressionOff)
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 15 }, name, false,
            juce::AudioParameterBoolAttributes()
                .withStringFromValueFunction ([] (bool value, int) { return juce::String (value ? "Off" : "On"); })
                .withValueFromStringFunction ([] (const juce::String& text)
                {
                    return text.trim().equalsIgnoreCase ("Off") || text.getIntValue() != 0;
                })));
    const auto& blendMix = CompressorParameters::compMix;
    addAmount ({ blendMix.id, blendMix.name, blendMix.unit, blendMix.minimum, blendMix.maximum, blendMix.step, blendMix.defaultValue }, 15);
    // Tube Drive and Xfrm Drive, appended with version hint 16.
    addAmount (BaParameters::tubeDrive, 16);
    addAmount (BaParameters::xfrmDrive, 16);
    // The USER sidechain EQ (docs/SidechainEq.md), appended with version hint 17. USER is
    // a switch of its own: an eighth Filter choice would move the seven recorded in a
    // host's automation.
    const auto addSwitch = [&layout] (const juce::String& id, const juce::String& name, bool initial, juce::String offText, juce::String onText)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 17 }, name, initial,
            juce::AudioParameterBoolAttributes()
                .withStringFromValueFunction ([offText, onText] (bool value, int) { return value ? onText : offText; })
                .withValueFromStringFunction ([onText] (const juce::String& text)
                {
                    return text.trim().equalsIgnoreCase (onText) || text.getIntValue() != 0;
                })));
    };
    addSwitch (SidechainEq::userIds[0], "SC Filter USER", false, "Off", "On");
    addSwitch (SidechainEq::userIds[1], "SC Filter USER 2", false, "Off", "On");
    addSwitch (SidechainEq::linkId, "SC EQ Link", true, "Unlinked", "Linked");
    const auto logRange = [] (float low, float high)
    {
        return juce::NormalisableRange<float> { low, high,
            [] (float start, float end, float v) { return juce::jlimit (start, end, start * std::pow (end / start, v)); },
            [] (float start, float end, float v) { return juce::jlimit (0.0f, 1.0f, std::log (v / start) / std::log (end / start)); },
            [] (float start, float end, float v) { return juce::jlimit (start, end, v); } };
    };
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < SidechainEq::bandCount; ++i)
        {
            const auto& initial = SidechainEq::defaults[i];
            const auto id = [&] (SidechainEq::Field field) { return juce::ParameterID { SidechainEq::parameterId (ch, i, field), 17 }; };
            const auto name = [&] (SidechainEq::Field field)
            {
                return juce::String (ch == 0 ? "SC EQ L/M " : "SC EQ R/S ") + SidechainEq::bandNames[i] + " " + SidechainEq::fieldNames[static_cast<std::size_t> (field)];
            };
            addSwitch (id (SidechainEq::on).getParamID(), name (SidechainEq::on), initial.on, "Off", "On");
            if (! SidechainEq::isCut (i))
            {
                juce::StringArray shapes;
                for (const auto* shape : SidechainEq::shapeNames) shapes.add (shape);
                layout.add (std::make_unique<juce::AudioParameterChoice> (id (SidechainEq::shape), name (SidechainEq::shape), shapes, initial.shape));
                layout.add (std::make_unique<juce::AudioParameterFloat> (id (SidechainEq::gain), name (SidechainEq::gain),
                    juce::NormalisableRange<float> { -SidechainEq::maximumGainDb, SidechainEq::maximumGainDb, 0.1f }, initial.gainDb,
                    juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                        [] (float value, int) { return (value > 0.05f ? "+" : "") + juce::String (std::abs (value) < 0.05f ? 0.0f : value, 1); })));
            }
            layout.add (std::make_unique<juce::AudioParameterFloat> (id (SidechainEq::frequency), name (SidechainEq::frequency),
                logRange (SidechainEq::minimumHz, SidechainEq::maximumHz), initial.frequencyHz,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([] (float value, int)
                    {
                        return value < 999.5f ? juce::String (juce::roundToInt (value)) + " Hz" : juce::String (value * 0.001f, value < 9995.0f ? 2 : 1) + " kHz";
                    })
                    .withValueFromStringFunction ([] (const juce::String& text)
                    {
                        return text.getFloatValue() * (text.containsIgnoreCase ("k") ? 1000.0f : 1.0f);
                    })));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id (SidechainEq::q), name (SidechainEq::q),
                logRange (SidechainEq::minimumQ, SidechainEq::maximumQ), initial.q,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float value, int) { return juce::String (value, 2); })));
        }
    // Each channel's DC Threshold, appended with version hint 18.
    for (const auto& spec : { CompressorParameters::dcThreshold, CompressorParameters::dcThreshold2 })
        addAmount ({ spec.id, spec.name, spec.unit, spec.minimum, spec.maximum, spec.step, spec.defaultValue }, 18);
    return layout;
}

BaParameters::Values PluginProcessor::readBaParameters() const noexcept
{
    const auto voicing = transformerVoicing.readAudio();
    const auto inputVoicing = inputTransformerVoicing.readAudio();
    const auto tube = tubeVoicing.readAudio();
    return { baIn->load (std::memory_order_relaxed), baOut->load (std::memory_order_relaxed),
        baLfm->load (std::memory_order_relaxed), baMix->load (std::memory_order_relaxed),
        baBypass->load (std::memory_order_relaxed) >= 0.5f,
        juce::roundToInt (baMonitor->load (std::memory_order_relaxed)),
        xfrmOut->load (std::memory_order_relaxed) >= 0.5f,
        xfrmAmount->load (std::memory_order_relaxed), voicing.voicing, voicing.levelMatch,
        inputVoicing.voicing, inputVoicing.levelMatch,
        inputXfrmOut->load (std::memory_order_relaxed) >= 0.5f,
        tube.voicing, tube.levelMatch, outputTubeOut->load (std::memory_order_relaxed) >= 0.5f,
        tubeAmount->load (std::memory_order_relaxed), gainTubeVoicing.readAudio().voicing,
        gainTubeOut->load (std::memory_order_relaxed) >= 0.5f,
        ampTubeOut->load (std::memory_order_relaxed) >= 0.5f,
        headroom->load (std::memory_order_relaxed), detectorVoicing.readAudio().voicing, unitVoicing.readAudio().voicing,
        air->load (std::memory_order_relaxed), airVoicing.readAudio().voicing,
        tubeDrive->load (std::memory_order_relaxed), xfrmDrive->load (std::memory_order_relaxed) };
}

juce::AudioProcessorParameter* PluginProcessor::getBypassParameter() const
{
    return parameters.getParameter (BaParameters::bypass.id);
}

CompressorParameters::Values PluginProcessor::readParameters() const noexcept
{
    CompressorParameters::Values values { input->load (std::memory_order_relaxed),
        threshold->load (std::memory_order_relaxed),
        attack->load (std::memory_order_relaxed),
        release->load (std::memory_order_relaxed),
        makeup->load (std::memory_order_relaxed),
        getSidechainFilter (0),
        fbff->load (std::memory_order_relaxed),
        calibration->load (std::memory_order_relaxed),
        releaseMod->load (std::memory_order_relaxed),
        dcThreshold->load (std::memory_order_relaxed) };
    values.secondIndependent = true;
    if (controlLinked->load (std::memory_order_relaxed) >= 0.5f)
    {
        // Linked: channel 1 plus the kept offsets, immediately (docs/ChannelMode.md).
        const auto follow = [this] (float first, std::size_t pair, const CompressorParameters::Specification& spec)
        {
            return std::clamp (first + controlLink->offset (pair), spec.minimum, spec.maximum);
        };
        values.second = { follow (values.inputDb, 0, CompressorParameters::input2), follow (values.thresholdDb, 1, CompressorParameters::threshold2),
            follow (values.attackMs, 2, CompressorParameters::attack2), follow (values.releaseMs, 3, CompressorParameters::release2),
            follow (values.makeupDb, 4, CompressorParameters::makeup2), values.scFilterMode, follow (values.fbffPercent, 6, CompressorParameters::fbff2),
            follow (values.calibrationDb, 7, CompressorParameters::calibration2),
            follow (values.dcThreshold, 9, CompressorParameters::dcThreshold2) };
    }
    else
        values.second = { input2->load (std::memory_order_relaxed), threshold2->load (std::memory_order_relaxed),
            attack2->load (std::memory_order_relaxed), release2->load (std::memory_order_relaxed),
            makeup2->load (std::memory_order_relaxed), getSidechainFilter (1),
            fbff2->load (std::memory_order_relaxed), calibration2->load (std::memory_order_relaxed),
            dcThreshold2->load (std::memory_order_relaxed) };
    values.channelMode = juce::roundToInt (channelMode->load (std::memory_order_relaxed));
    values.stereoLinkPercent = stereoLink->load (std::memory_order_relaxed);
    for (std::size_t ch = 0; ch < 2; ++ch) values.off[ch] = compOff[ch]->load (std::memory_order_relaxed) >= 0.5f;
    values.mixPercent = compMix->load (std::memory_order_relaxed);
    if (values.scFilterMode == SidechainEq::userMode || values.second.scFilterMode == SidechainEq::userMode)
        values.eq = { readSidechainEq (0), readSidechainEq (isSidechainEqLinked() ? 0 : 1) };
    return values;
}

SidechainEq::Settings PluginProcessor::readSidechainEq (std::size_t channel) const noexcept
{
    SidechainEq::Settings settings;
    for (std::size_t i = 0; i < settings.size(); ++i)
    {
        const auto value = [&] (SidechainEq::Field field, float otherwise)
        {
            const auto* source = scEq[channel][i][static_cast<std::size_t> (field)];
            return source != nullptr ? source->load (std::memory_order_relaxed) : otherwise;
        };
        settings[i] = { value (SidechainEq::on, 1.0f) >= 0.5f, juce::roundToInt (value (SidechainEq::shape, SidechainEq::peak)),
            value (SidechainEq::frequency, 1000.0f), value (SidechainEq::gain, 0.0f), value (SidechainEq::q, 1.0f) };
    }
    return settings;
}

float PluginProcessor::getThresholdAtInput (int channel) const noexcept
{
    const auto c = readParameters().controls (channel);
    return c.thresholdDb + static_cast<float> (CompressorParameters::sidechainBias (c.dcThreshold).thresholdShiftDb) - c.inputDb - c.calibrationDb;
}

int PluginProcessor::getSidechainFilter (int channel) const noexcept
{
    const auto ch = static_cast<std::size_t> (channel);
    return scUser[ch]->load (std::memory_order_relaxed) >= 0.5f ? SidechainEq::userMode
        : juce::roundToInt ((channel == 0 ? scFilter : scFilter2)->load (std::memory_order_relaxed));
}

namespace
{
void setAsGesture (juce::RangedAudioParameter& parameter, float value, bool held = false)
{
    const auto normalized = parameter.convertTo0to1 (value);
    if (juce::approximatelyEqual (normalized, parameter.getValue())) return;
    if (! held) parameter.beginChangeGesture();
    parameter.setValueNotifyingHost (normalized);
    if (! held) parameter.endChangeGesture();
}
}

juce::RangedAudioParameter& PluginProcessor::getRangedParameter (const juce::String& id) const
{
    if (auto* found = parameters.getParameter (id)) return *found;
    jassertfalse; // A control names a parameter the plugin doesn't have.
    throw std::invalid_argument ("Unknown parameter: " + id.toStdString());
}

void PluginProcessor::holdSidechainFilter (int channel, bool held)
{
    const auto ch = static_cast<std::size_t> (channel);
    if (filterHeld[ch] == held) return;
    filterHeld[ch] = held;
    for (const juce::String id : { channel == 0 ? CompressorParameters::scFilterId : CompressorParameters::scFilter2Id, SidechainEq::userIds[ch] })
    {
        if (held) getRangedParameter (id).beginChangeGesture();
        else getRangedParameter (id).endChangeGesture();
    }
}

void PluginProcessor::setSidechainFilter (int channel, int position)
{
    const auto user = position >= SidechainEq::userMode;
    const auto held = filterHeld[static_cast<std::size_t> (channel)];
    // The fixed position stays where it was under USER, and comes first otherwise, so
    // neither order passes through a filter that was not chosen.
    if (! user)
        setAsGesture (*parameters.getParameter (channel == 0 ? CompressorParameters::scFilterId : CompressorParameters::scFilter2Id), static_cast<float> (position), held);
    setAsGesture (*parameters.getParameter (SidechainEq::userIds[static_cast<std::size_t> (channel)]), user ? 1.0f : 0.0f, held);
}

void PluginProcessor::copySidechainEq (std::size_t from, std::size_t to)
{
    for (std::size_t band = 0; band < SidechainEq::bandCount; ++band)
        for (std::size_t field = 0; field < SidechainEq::fieldIds.size(); ++field)
            if (const auto f = static_cast<SidechainEq::Field> (field); SidechainEq::hasField (band, f))
                setAsGesture (*parameters.getParameter (SidechainEq::parameterId (to, band, f)),
                    parameters.getRawParameterValue (SidechainEq::parameterId (from, band, f))->load());
}

void PluginProcessor::setSidechainEqLinked (bool linked, int shown)
{
    if (linked == isSidechainEqLinked()) return;
    if (linked)
    {
        if (shown == 1) copySidechainEq (1, 0);
        setSidechainFilter (1 - shown, getSidechainFilter (shown));
    }
    else copySidechainEq (0, 1);
    setAsGesture (*parameters.getParameter (SidechainEq::linkId), linked ? 1.0f : 0.0f);
}

double PluginProcessor::getDetectorRate() const noexcept
{
    const auto rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    return rate * OversamplingChoice::factorFor (getOversampling(), rate);
}

PluginProcessor::~PluginProcessor()
{
}

//==============================================================================
const juce::String PluginProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PluginProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool PluginProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool PluginProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double PluginProcessor::getTailLengthSeconds() const
{
    return TransformerSettings::tailSeconds;
}

int PluginProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int PluginProcessor::getCurrentProgram()
{
    return 0;
}

void PluginProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String PluginProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    // Steinberg's VST3 validator fails plugins whose single default program has no name
    return "Default";
}

void PluginProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    setLatencySamples (signalPath.prepare (sampleRate, samplesPerBlock, readParameters(), readBaParameters()));
    currentGainReductionDb.store (0.0f, std::memory_order_relaxed);
    for (auto& reduction : channelGainReductionDb) reduction.store (0.0f, std::memory_order_relaxed);
    levelPeaks.reset();
    levelHistory.prepare (sampleRate);
}

void PluginProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

void PluginProcessor::reset()
{
    // Hosts call this as audio stops or jumps. The sound's own state carries on.
    signalPath.interrupted();
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    processAudio (buffer, midiMessages, false);
}

void PluginProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    processAudio (buffer, midiMessages, true);
}

void PluginProcessor::processAudio (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages, bool forceBypass)
{
    juce::ignoreUnused (midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear output channels without a corresponding input.
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    auto baValues = readBaParameters();
    baValues.bypassed = baValues.bypassed || forceBypass;
    const auto blockPeakDb = signalPath.process (buffer, totalNumInputChannels, readParameters(), baValues, &levelPeaks, &levelHistory);
    currentGainReductionDb.store (blockPeakDb, std::memory_order_relaxed);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto i = static_cast<std::size_t> (ch);
        channelGainReductionDb[i].store (signalPath.getChannelReductionDb (ch), std::memory_order_relaxed);
        PeakAccumulator::publish (levelPeaks.reductionDb[i], signalPath.getChannelReductionDb (ch));
    }
    levelPeaks.blocks.fetch_add (1, std::memory_order_release);
}

//==============================================================================
bool PluginProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

juce::String PluginProcessor::exportTransformerVoicing (bool inputStage) const
{
    return exportWorkbench ((inputStage ? inputTransformerVoicing : transformerVoicing).toJson(),
        "transformer", inputStage ? "VTB9046 line input" : "VTB1148 output");
}

juce::String PluginProcessor::exportTubeVoicing() const
{
    return exportWorkbench (tubeVoicing.toJson(), "tube", "12BH7 cathode follower");
}

juce::String PluginProcessor::exportGainTubeVoicing() const
{
    return exportWorkbench (gainTubeVoicing.toJson(), "gainTube", "5670 / 6386 balanced gain cell");
}

juce::String PluginProcessor::exportDetectorVoicing() const
{
    return exportWorkbench (detectorVoicing.toJson(), "detector", "12AL5 sidechain detector");
}

juce::String PluginProcessor::exportAirVoicing() const
{
    return exportWorkbench (airVoicing.toJson(), "air", "6BA6 split-load bloom stage");
}

juce::String PluginProcessor::exportUnitVoicing() const
{
    return exportWorkbench (unitVoicing.toJson(), "unit", "L/R channel parts");
}

juce::String PluginProcessor::exportWorkbench (juce::String text, const char* field, const char* stage) const
{
    auto json = juce::JSON::parse (text);
    json.getDynamicObject()->setProperty (field, stage);
    auto context = std::make_unique<juce::DynamicObject>();
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            context->setProperty (ranged->paramID, ranged->convertFrom0to1 (ranged->getValue()));
    json.getDynamicObject()->setProperty ("processorParameters", juce::var (context.release()));
    json.getDynamicObject()->setProperty ("sampleRate", getSampleRate());
    return juce::JSON::toString (json, true);
}

//==============================================================================
juce::var PluginProcessor::getPanelSetting (const juce::Identifier& name, const juce::var& fallback) const
{
    const auto settings = parameters.state.getChildWithName ("PANEL_SETTINGS");
    return settings.hasProperty (name) ? settings.getProperty (name) : fallback;
}

void PluginProcessor::setPanelSetting (const juce::Identifier& name, const juce::var& value)
{
    parameters.state.getOrCreateChildWithName ("PANEL_SETTINGS", nullptr).setProperty (name, value, nullptr);
}

void PluginProcessor::setOversampling (int choice)
{
    setPanelSetting ("oversampling", OversamplingChoice::bounded (choice));
    applyOversampling();
}

void PluginProcessor::applyOversampling()
{
    // Outside the path's own lock: a host may prepare the plugin again from in here.
    if (const auto latency = signalPath.setOversampling (getOversampling(), readParameters(), readBaParameters()))
        setLatencySamples (*latency);
}

namespace
{
constexpr std::array<std::pair<const char*, float>, 5> earlierDefaults { { { CompressorParameters::threshold.id, -18.0f },
    { CompressorParameters::threshold2.id, -18.0f }, { BaParameters::headroom.id, 14.0f }, { BaParameters::tubeDrive.id, 50.0f }, { BaParameters::xfrmDrive.id, 50.0f } } };
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    state.addChild (juce::ValueTree ("TRANSFORMER_VOICING",
        { { "json", transformerVoicing.toJson() } }), -1, nullptr);
    state.addChild (juce::ValueTree ("INPUT_TRANSFORMER_VOICING",
        { { "json", inputTransformerVoicing.toJson() } }), -1, nullptr);
    state.addChild (juce::ValueTree ("TUBE_VOICING",
        { { "json", tubeVoicing.toJson() } }), -1, nullptr);
    state.addChild (juce::ValueTree ("GAIN_TUBE_VOICING",
        { { "json", gainTubeVoicing.toJson() } }), -1, nullptr);
    state.addChild (juce::ValueTree ("DETECTOR_VOICING",
        { { "json", detectorVoicing.toJson() } }), -1, nullptr);
    state.addChild (juce::ValueTree ("UNIT_VOICING",
        { { "json", unitVoicing.toJson() } }), -1, nullptr);
    state.addChild (juce::ValueTree ("AIR_VOICING",
        { { "json", airVoicing.toJson() } }), -1, nullptr);
    state.addChild (controlLink->saveOffsets(), -1, nullptr);
    state.setProperty (BaParameters::defaultsVersionId, BaParameters::defaultsVersion, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (parameters.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            const auto voicing = state.getChildWithName ("TRANSFORMER_VOICING");
            if (! voicing.isValid() || ! transformerVoicing.restoreJson (voicing.getProperty ("json").toString()))
                transformerVoicing.resetAll();
            state.removeChild (voicing, nullptr);
            // Sessions before the input transformer existed restore its defaults.
            const auto inputVoicing = state.getChildWithName ("INPUT_TRANSFORMER_VOICING");
            if (! inputVoicing.isValid() || ! inputTransformerVoicing.restoreJson (inputVoicing.getProperty ("json").toString()))
                inputTransformerVoicing.resetAll();
            state.removeChild (inputVoicing, nullptr);
            // Sessions before the output tube existed restore its defaults.
            const auto tube = state.getChildWithName ("TUBE_VOICING");
            if (! tube.isValid() || ! tubeVoicing.restoreJson (tube.getProperty ("json").toString()))
                tubeVoicing.resetAll();
            state.removeChild (tube, nullptr);
            // Sessions before the gain tube existed restore its defaults.
            const auto gainTube = state.getChildWithName ("GAIN_TUBE_VOICING");
            if (! gainTube.isValid() || ! gainTubeVoicing.restoreJson (gainTube.getProperty ("json").toString()))
                gainTubeVoicing.resetAll();
            state.removeChild (gainTube, nullptr);
            // Sessions before the detector keep the Digital law: their FB/FF was set
            // for it (and defaulted to FF, where the 12AL5 over-compresses).
            const auto detector = state.getChildWithName ("DETECTOR_VOICING");
            if (! detector.isValid() || ! detectorVoicing.restoreJson (detector.getProperty ("json").toString()))
            {
                DetectorVoicing::Values digital;
                digital[DetectorVoicing::detector] = 1.0f;
                detectorVoicing.resetAll();
                detectorVoicing.setCurrent (digital);
            }
            state.removeChild (detector, nullptr);
            // Sessions before the Unit stage keep identical channels (Amount 0).
            const auto unit = state.getChildWithName ("UNIT_VOICING");
            if (! unit.isValid() || ! unitVoicing.restoreJson (unit.getProperty ("json").toString()))
            {
                UnitVoicing::Values identical;
                identical[UnitVoicing::amount] = 0.0f;
                unitVoicing.resetAll();
                unitVoicing.setCurrent (identical);
            }
            state.removeChild (unit, nullptr);
            // Sessions before AIR restore the Air tube's defaults (AIR itself defaults to 0 %).
            const auto airState = state.getChildWithName ("AIR_VOICING");
            if (! airState.isValid() || ! airVoicing.restoreJson (airState.getProperty ("json").toString()))
                airVoicing.resetAll();
            state.removeChild (airState, nullptr);
            // The retired xfrmModel choice (2026-10-22 builds only) has no parameter now.
            state.removeChild (state.getChildWithProperty ("id", "xfrmModel"), nullptr);
            // Sessions before Channel mode have one set of compressor controls: channel 2
            // takes channel 1's (docs/ChannelMode.md).
            const auto hasSecondChannel = state.getChildWithProperty ("id", CompressorParameters::threshold2.id).isValid();
            // Sessions before per-channel Calibration: channel 2 takes channel 1's.
            const auto hasSecondCalibration = state.getChildWithProperty ("id", CompressorParameters::calibration2.id).isValid();
            // Sessions before Threshold, Headroom and the drives got new defaults open as they did
            // before that. One can lack the parameter, or have it with no value: that is how the state tree
            // saves a parameter an even older session didn't have.
            if (static_cast<int> (state.getProperty (BaParameters::defaultsVersionId, 1)) < BaParameters::defaultsVersion)
                for (const auto& [id, value] : earlierDefaults)
                {
                    auto saved = state.getChildWithProperty ("id", id);
                    if (! saved.isValid())
                    {
                        saved = juce::ValueTree ("PARAM", { { "id", id } });
                        state.appendChild (saved, nullptr);
                    }
                    if (! saved.hasProperty ("value")) saved.setProperty ("value", value, nullptr);
                }
            const auto linkOffsets = state.getChildWithName ("CONTROL_LINK").createCopy();
            state.removeChild (state.getChildWithName ("CONTROL_LINK"), nullptr);
            gainLink->beginStateRestore();
            controlLink->beginStateRestore();
            parameters.replaceState (state);
            if (! hasSecondChannel)
                for (const auto& [first, second] : CompressorParameters::channelPairs)
                    if (auto* target = parameters.getParameter (second))
                        target->setValueNotifyingHost (parameters.getParameter (first)->getValue());
            if (! hasSecondCalibration)
                parameters.getParameter (CompressorParameters::calibration2.id)
                    ->setValueNotifyingHost (parameters.getParameter (CompressorParameters::calibration.id)->getValue());
            controlLink->endStateRestore();
            controlLink->restoreOffsets (linkOffsets);
            gainLink->endStateRestore();
            applyOversampling();
        }
    }
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}
