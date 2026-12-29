#include <PluginProcessor.h>
#include <FrontPanel.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <functional>

// Channel mode and per-channel controls (owner decisions 2026-10-24, docs/ChannelMode.md).
namespace
{
juce::RangedAudioParameter* parameter (PluginProcessor& processor, const char* id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
            return ranged;
    return nullptr;
}
void set (PluginProcessor& processor, const char* id, float value)
{
    auto* p = parameter (processor, id);
    REQUIRE (p != nullptr);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}
// The compressor alone at 192 kHz: 1 kHz in the left channel at -8 dBFS (16 dB over
// the threshold), the right silent; returns each channel's settled gain reduction.
std::array<float, 2> oneSided (bool analog, int mode, float linkPercent)
{
    StereoCompressor compressor;
    CompressorParameters::Values v;
    v.thresholdDb = -24.0f;
    v.channelMode = mode;
    v.stereoLinkPercent = linkPercent;
    compressor.prepare (192000.0, v);
    compressor.setDetector ({ analog, 0.0 });
    juce::AudioBuffer<float> block (2, 1024);
    for (int start = 0; start < 192000; start += 1024)
    {
        for (int n = 0; n < 1024; ++n)
        {
            block.setSample (0, n, static_cast<float> (std::pow (10.0, -8.0 / 20.0) * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (start + n) / 192000.0)));
            block.setSample (1, n, 0.0f);
        }
        compressor.process (block, 2);
    }
    return { compressor.getGainReductionDb (0), compressor.getGainReductionDb (1) };
}
// The plugin with `setup` applied, a 1 kHz stereo signal (left, right amplitudes).
juce::AudioBuffer<float> render (std::function<void (PluginProcessor&)> setup, float left, float right, int blocks = 188,
    std::function<void (PluginProcessor&, int)> during = {})
{
    PluginProcessor processor;
    setup (processor);
    processor.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> out (2, 512 * blocks);
    for (int block = 0; block < blocks; ++block)
    {
        if (during) during (processor, block);
        juce::AudioBuffer<float> b (2, 512);
        for (int n = 0; n < 512; ++n)
        {
            const auto x = static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (block * 512 + n) / 48000.0));
            b.setSample (0, n, left * x);
            b.setSample (1, n, right * x);
        }
        processor.processBlock (b, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, block * 512, b, ch, 0, 512);
    }
    return out;
}
void identicalUnit (PluginProcessor& processor)
{
    UnitVoicing::Values identical;
    identical[UnitVoicing::amount] = 0.0f;
    processor.getUnitVoicing().setCurrent (identical);
}
}

TEST_CASE ("Channel mode, Stereo Link, Control Link and channel 2's controls are appended", "[channel-mode][parameters]")
{
    PluginProcessor processor;
    auto* mode = dynamic_cast<juce::AudioParameterChoice*> (parameter (processor, "channelMode"));
    REQUIRE (mode != nullptr);
    CHECK (mode->choices == juce::StringArray { "L/R Linked", "L/R Unlinked", "L/R Variable", "M/S Linked", "M/S Unlinked", "M/S Variable" });
    CHECK (mode->getIndex() == 0);
    CHECK (mode->getVersionHint() == 12);
    CHECK (parameter (processor, "stereoLink")->convertFrom0to1 (parameter (processor, "stereoLink")->getDefaultValue()) == Catch::Approx (100.0f));
    auto* link = dynamic_cast<juce::AudioParameterBool*> (parameter (processor, "controlLink"));
    REQUIRE (link != nullptr);
    CHECK (link->get());
    CHECK (static_cast<juce::AudioProcessorParameter*> (link)->getText (1.0f, 16) == "Linked");
    for (const auto& [first, second] : CompressorParameters::channelPairs)
    {
        auto* a = parameter (processor, first);
        auto* b = parameter (processor, second);
        REQUIRE (a != nullptr);
        REQUIRE (b != nullptr);
        // Calibration became per channel later, USER came with the sidechain EQ, then DC Threshold.
        CHECK (b->getVersionHint() == (juce::String (second) == "calibration2" ? 14 : juce::String (second) == "scUser2" ? 17 : juce::String (second) == "dcThreshold2" ? 18 : 12));
        CHECK (b->getName (32) == a->getName (32) + " 2");
        CHECK (b->getNormalisableRange().start == Catch::Approx (a->getNormalisableRange().start));
        CHECK (b->getNormalisableRange().end == Catch::Approx (a->getNormalisableRange().end));
        CHECK (b->getDefaultValue() == Catch::Approx (a->getDefaultValue()));
        CHECK (processor.getParameters().indexOf (b) > processor.getParameters().indexOf (parameter (processor, "headroom")));
    }
}

TEST_CASE ("Linked, Unlinked and Variable treat a one-sided signal as hardware links do", "[channel-mode][link]")
{
    for (bool analog : { false, true })
    {
        const auto linked = oneSided (analog, 0, 100.0f), unlinked = oneSided (analog, 1, 100.0f);
        const auto half = oneSided (analog, 2, 50.0f), full = oneSided (analog, 2, 100.0f), none = oneSided (analog, 2, 0.0f);
        CAPTURE (analog, linked[0], linked[1], unlinked[0], unlinked[1], half[0], half[1]);
        // Linked: the silent channel follows the loud one.
        CHECK (linked[1] == Catch::Approx (linked[0]).margin (0.05));
        CHECK (linked[0] > 5.0f);
        // Unlinked: the silent channel stays at unity.
        CHECK (unlinked[1] < 0.01f);
        CHECK (unlinked[0] == Catch::Approx (analog ? unlinked[0] : linked[0]).margin (0.05));
        // Variable: in between; at 100% it is Linked and at 0% Unlinked.
        CHECK (half[1] > 0.1f * half[0]);
        CHECK (half[1] < 0.9f * half[0]);
        CHECK (full[1] == Catch::Approx (linked[1]).margin (0.1));
        CHECK (none[1] < 0.01f);
    }
}

TEST_CASE ("M/S modes compress Mid and Side and return exactly to L/R", "[channel-mode][mid-side]")
{
    // A neutral chain (threshold 0, every stage out) in M/S Unlinked is the input itself.
    const auto neutral = [] (int mode)
    {
        return render ([mode] (PluginProcessor& p)
        {
            set (p, "channelMode", static_cast<float> (mode));
            set (p, "threshold", 0.0f);
            for (const auto* id : { "xfrmOut", "inputXfrmOut", "outputTubeOut", "gainTubeOut", "ampTubeOut" }) set (p, id, 1.0f);
            identicalUnit (p);
        }, 0.3f, 0.1f, 40);
    };
    const auto lr = neutral (1), ms = neutral (4);
    float error = 0, peak = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 4096; i < lr.getNumSamples(); ++i)
        {
            error = std::max (error, std::abs (lr.getSample (ch, i) - ms.getSample (ch, i)));
            peak = std::max (peak, std::abs (lr.getSample (ch, i)));
        }
    CAPTURE (error, peak);
    CHECK (error < 1.0e-6f * peak);
    // A mono signal is pure Mid: in M/S it stays mono through the whole compressing chain.
    const auto mono = render ([] (PluginProcessor& p)
    {
        set (p, "channelMode", 4.0f);
        set (p, "threshold", -30.0f);
        identicalUnit (p);
    }, 0.4f, 0.4f, 60);
    float side = 0;
    for (int i = 4096; i < mono.getNumSamples(); ++i) side = std::max (side, std::abs (mono.getSample (0, i) - mono.getSample (1, i)));
    CHECK (side < 1.0e-5f);
    // Side alone (L = -R) compresses on channel 2's controls: with Side's threshold
    // high it passes untouched while Mid's threshold is low.
    const auto sideOnly = [] (float sideThreshold)
    {
        const auto out = render ([sideThreshold] (PluginProcessor& p)
        {
            set (p, "channelMode", 4.0f);
            set (p, "controlLink", 0.0f);
            set (p, "threshold", -40.0f);
            set (p, "threshold2", sideThreshold);
            identicalUnit (p);
        }, 0.3f, -0.3f, 60);
        return out.getRMSLevel (0, 4096, out.getNumSamples() - 4096);
    };
    CHECK (juce::Decibels::gainToDecibels (sideOnly (-40.0f) / sideOnly (0.0f)) < -3.0f);
}

TEST_CASE ("Each channel has its own controls when the control link is off", "[channel-mode][controls]")
{
    // L/R Unlinked, identical signals: a lower threshold on channel 2 compresses it more.
    const auto out = render ([] (PluginProcessor& p)
    {
        set (p, "channelMode", 1.0f);
        set (p, "controlLink", 0.0f);
        set (p, "threshold", -10.0f);
        set (p, "threshold2", -30.0f);
        identicalUnit (p);
    }, 0.4f, 0.4f);
    const auto difference = juce::Decibels::gainToDecibels (out.getRMSLevel (0, 48000, 48000) / out.getRMSLevel (1, 48000, 48000));
    CAPTURE (difference);
    CHECK (difference > 3.0f);
}

TEST_CASE ("The control link keeps the offset and works immediately on the audio thread", "[channel-mode][controls][link]")
{
    PluginProcessor processor;
    identicalUnit (processor);
    // Unlinked, set an offset of 6 dB on channel 2, then link: nothing moves.
    set (processor, "controlLink", 0.0f);
    set (processor, "threshold", -18.0f);
    set (processor, "threshold2", -24.0f);
    set (processor, "controlLink", 1.0f);
    CHECK (parameter (processor, "threshold")->convertFrom0to1 (parameter (processor, "threshold")->getValue()) == Catch::Approx (-18.0f));
    // Moving channel 1 moves channel 2 by the same amount (the message thread syncs the
    // displayed value; the audio already uses it).
    set (processor, "threshold", -10.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    CHECK (parameter (processor, "threshold2")->convertFrom0to1 (parameter (processor, "threshold2")->getValue()) == Catch::Approx (-16.0f).margin (0.01f));
    CHECK (processor.readParameters().second.thresholdDb == Catch::Approx (-16.0f).margin (0.01f));
    // Clamped at the end, the offset is kept for the way back.
    set (processor, "threshold", -38.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    CHECK (processor.readParameters().second.thresholdDb == Catch::Approx (-40.0f));
    set (processor, "threshold", -20.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    CHECK (processor.readParameters().second.thresholdDb == Catch::Approx (-26.0f).margin (0.01f));
    // Moving channel 2 moves channel 1.
    set (processor, "attack2", 10.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    CHECK (parameter (processor, "attack")->convertFrom0to1 (parameter (processor, "attack")->getValue()) == Catch::Approx (10.0f).margin (0.05f));
}

namespace
{
// What the host hears about one parameter.
struct HostGestures : juce::AudioProcessorListener
{
    HostGestures (PluginProcessor& p, const char* id) : processor (p), index (parameter (p, id)->getParameterIndex()) { processor.addListener (this); }
    ~HostGestures() override { processor.removeListener (this); }
    void audioProcessorParameterChanged (juce::AudioProcessor*, int i, float) override { changes += i == index ? 1 : 0; }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i) override { grabs += i == index ? 1 : 0; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int i) override { releases += i == index ? 1 : 0; }
    PluginProcessor& processor;
    int index, changes = 0, grabs = 0, releases = 0;
};
}

TEST_CASE ("A linked control is grabbed and released once per drag", "[channel-mode][controls][link]")
{
    struct Pair { const char *link, *leader, *partner; };
    for (const auto& pair : { Pair { "controlLink", "threshold", "threshold2" }, Pair { "controlLink", "threshold2", "threshold" },
             Pair { "ioLink", "inGain", "outGain" }, Pair { "ioLink", "outGain", "inGain" } })
    {
        CAPTURE (pair.leader);
        PluginProcessor processor;
        set (processor, pair.link, 1.0f);
        auto* leader = parameter (processor, pair.leader);
        HostGestures host (processor, pair.partner);
        auto* loop = juce::MessageManager::getInstance();
        leader->beginChangeGesture();
        for (int i = 1; i <= 8; ++i)
        {
            leader->setValueNotifyingHost (0.5f + 0.02f * static_cast<float> (i));
            loop->runDispatchLoopUntil (40);
        }
        CHECK (host.changes > 2);
        CHECK (host.grabs == 1);
        CHECK (host.releases == 0);
        leader->endChangeGesture();
        loop->runDispatchLoopUntil (100);
        CHECK (host.grabs == 1);
        CHECK (host.releases == 1);
        // Without a held leader (automation), each move is whole.
        leader->setValueNotifyingHost (0.4f);
        loop->runDispatchLoopUntil (100);
        CHECK (host.grabs == 2);
        CHECK (host.releases == 2);
        // Turning the link off mid-drag still lets go.
        leader->beginChangeGesture();
        leader->setValueNotifyingHost (0.6f);
        loop->runDispatchLoopUntil (100);
        set (processor, pair.link, 0.0f);
        leader->endChangeGesture();
        loop->runDispatchLoopUntil (100);
        CHECK (host.grabs == 3);
        CHECK (host.releases == 3);
    }
}

TEST_CASE ("Older sessions get channel 2 from channel 1, and link offsets survive a reload", "[channel-mode][state]")
{
    PluginProcessor processor;
    set (processor, "threshold", -27.0f);
    set (processor, "release", 900.0f);
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize()));
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    for (const auto& [first, second] : CompressorParameters::channelPairs)
        tree.removeChild (tree.getChildWithProperty ("id", second), nullptr);
    tree.removeChild (tree.getChildWithName ("CONTROL_LINK"), nullptr);
    tree.removeProperty (BaParameters::defaultsVersionId, nullptr); // As the earlier defaults are filled in.
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);
    PluginProcessor older;
    older.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (parameter (older, "threshold2")->convertFrom0to1 (parameter (older, "threshold2")->getValue()) == Catch::Approx (-27.0f));
    CHECK (parameter (older, "release2")->convertFrom0to1 (parameter (older, "release2")->getValue()) == Catch::Approx (900.0f));
    CHECK (older.readParameters().second.thresholdDb == Catch::Approx (-27.0f));
    // A linked offset reloads exactly.
    set (older, "controlLink", 0.0f);
    set (older, "makeup2", 4.0f);
    set (older, "controlLink", 1.0f);
    older.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (restored.readParameters().second.makeupDb == Catch::Approx (4.0f));
}

TEST_CASE ("Calibration is per channel, appended after AIR", "[channel-mode][controls][calibration]")
{
    PluginProcessor processor;
    auto* second = parameter (processor, "calibration2");
    REQUIRE (second != nullptr);
    CHECK (processor.getParameters().indexOf (second) == processor.getParameters().size() - 83);
    CHECK (second->getCurrentValueAsText() == "0.0");

    // L/R Unlinked, identical signals: more Calibration on channel 2 compresses it more.
    const auto out = render ([] (PluginProcessor& p)
    {
        set (p, "channelMode", 1.0f);
        set (p, "controlLink", 0.0f);
        for (const auto* id : { "threshold", "threshold2" }) set (p, id, -18.0f);
        set (p, "calibration2", 12.0f);
        identicalUnit (p);
    }, 0.4f, 0.4f);
    const auto difference = juce::Decibels::gainToDecibels (out.getRMSLevel (0, 48000, 48000) / out.getRMSLevel (1, 48000, 48000));
    CAPTURE (difference);
    CHECK (difference > 3.0f);
}

TEST_CASE ("Sessions before per-channel Calibration give channel 2 channel 1's", "[channel-mode][state][calibration]")
{
    PluginProcessor processor;
    set (processor, "controlLink", 0.0f);
    set (processor, "calibration", 6.0f);
    set (processor, "calibration2", -3.0f);
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize()));
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.removeChild (tree.getChildWithProperty ("id", "calibration2"), nullptr);
    auto link = tree.getChildWithName ("CONTROL_LINK");
    REQUIRE (link.isValid());
    link.removeProperty ("calibration2", nullptr);
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);

    PluginProcessor older;
    older.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (parameter (older, "calibration2")->convertFrom0to1 (parameter (older, "calibration2")->getValue()) == Catch::Approx (6.0f));
    CHECK (older.readParameters().second.calibrationDb == Catch::Approx (6.0f));
    // Linking afterwards starts level: channel 2 stays at channel 1's value.
    set (older, "controlLink", 1.0f);
    CHECK (older.readParameters().second.calibrationDb == Catch::Approx (6.0f));
}

TEST_CASE ("Switching between L/R and M/S crossfades without a step", "[channel-mode][smoothing]")
{
    const auto setup = [] (PluginProcessor& p) { set (p, "threshold", -24.0f); };
    const auto steady = render (setup, 0.4f, 0.2f);
    const auto switched = render (setup, 0.4f, 0.2f, 188, [] (PluginProcessor& p, int block)
    {
        if (block == 60) set (p, "channelMode", 5.0f);
        if (block == 120) set (p, "channelMode", 1.0f);
    });
    float largest = 0, reference = 0;
    for (int i = 4096; i < switched.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
        {
            largest = std::max (largest, std::abs (switched.getSample (ch, i) - switched.getSample (ch, i - 1)));
            reference = std::max (reference, std::abs (steady.getSample (ch, i) - steady.getSample (ch, i - 1)));
        }
    CAPTURE (largest, reference);
    CHECK (largest < 1.2f * reference); // A click would be many times the largest step.
}

TEST_CASE ("Each channel has its own gain reduction meter, named by the mode", "[channel-mode][meters][editor]")
{
    // L/R Unlinked, the left channel alone over the threshold: only its meter moves.
    PluginProcessor processor;
    set (processor, "channelMode", 1.0f);
    set (processor, "threshold", -30.0f);
    identicalUnit (processor);
    processor.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    for (int block = 0; block < 100; ++block)
    {
        juce::AudioBuffer<float> b (2, 512);
        for (int n = 0; n < 512; ++n)
        {
            b.setSample (0, n, 0.5f * static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (block * 512 + n) / 48000.0)));
            b.setSample (1, n, 0.0f);
        }
        processor.processBlock (b, midi);
    }
    CAPTURE (processor.getGainReductionDb (0), processor.getGainReductionDb (1));
    CHECK (processor.getGainReductionDb (0) > 4.0f);
    CHECK (processor.getGainReductionDb (1) < 0.01f);
    CHECK (processor.getGainReductionDb() == Catch::Approx (processor.getGainReductionDb (0)));
    // The front panel shows each channel's own: its tube glows with its gain
    // reduction, and the channels are named L/R, or M/S in an M/S mode.
    FrontPanel panel (processor);
    panel.updateDisplays();
    CHECK (panel.tube (0).getGlow() > 0.3f);
    CHECK (panel.tube (1).getGlow() == Catch::Approx (0.0f));
    CHECK (panel.channelName (0) == "L");
    CHECK (panel.channelName (1) == "R");
    set (processor, "channelMode", 4.0f);
    panel.updateDisplays();
    CHECK (panel.channelName (0) == "M");
    CHECK (panel.channelName (1) == "S");
}

namespace
{
// Every tube and iron out: what remains is the compressor's own gain.
void stagesOut (PluginProcessor& processor)
{
    for (const auto* id : { "xfrmOut", "inputXfrmOut", "outputTubeOut", "gainTubeOut", "ampTubeOut" }) set (processor, id, 1.0f);
    identicalUnit (processor);
}
float largestDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int channel, int from = 4096)
{
    float result = 0;
    for (int i = from; i < a.getNumSamples(); ++i) result = std::max (result, std::abs (a.getSample (channel, i) - b.getSample (channel, i)));
    return result;
}
float largestStep (const juce::AudioBuffer<float>& a, int channel, int from, int to)
{
    float result = 0;
    for (int i = from + 1; i < to; ++i) result = std::max (result, std::abs (a.getSample (channel, i) - a.getSample (channel, i - 1)));
    return result;
}
void useDigitalDetector (PluginProcessor& processor)
{
    DetectorVoicing::Values digital;
    digital[DetectorVoicing::detector] = 1.0f;
    processor.getDetectorVoicing().setCurrent (digital);
}
}

TEST_CASE ("The compression switches and Comp Mix are appended after Calibration 2", "[comp-off][comp-mix][parameters]")
{
    PluginProcessor processor;
    const auto count = processor.getParameters().size();
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto& [id, name] = CompressorParameters::compressionOff[static_cast<std::size_t> (ch)];
        auto* off = dynamic_cast<juce::AudioParameterBool*> (parameter (processor, id));
        REQUIRE (off != nullptr);
        CHECK_FALSE (off->get());
        CHECK (off->getVersionHint() == 15);
        CHECK (off->getName (32) == name);
        CHECK (static_cast<juce::AudioProcessorParameter*> (off)->getText (1.0f, 16) == "Off");
        CHECK (static_cast<juce::AudioProcessorParameter*> (off)->getText (0.0f, 16) == "On");
        CHECK (static_cast<juce::AudioProcessorParameter*> (off)->getValueForText ("Off") == 1.0f);
        CHECK (static_cast<juce::AudioProcessorParameter*> (off)->getValueForText ("On") == 0.0f);
        CHECK (processor.getParameters().indexOf (off) == count - 82 + ch);
    }
    auto* mix = parameter (processor, "compMix");
    REQUIRE (mix != nullptr);
    CHECK (mix->getVersionHint() == 15);
    CHECK (mix->convertFrom0to1 (mix->getDefaultValue()) == Catch::Approx (100.0f));
    CHECK (processor.getParameters().indexOf (mix) == count - 80);
}

TEST_CASE ("OFF removes one channel's compression and leaves the other's", "[comp-off]")
{
    for (bool analog : { true, false })
        for (int mode : { 0, 1, 2, 3, 4, 5 })
        {
            CAPTURE (analog, mode);
            PluginProcessor processor;
            if (! analog) useDigitalDetector (processor);
            set (processor, "channelMode", static_cast<float> (mode));
            set (processor, "stereoLink", 50.0f);
            set (processor, "threshold", -36.0f);
            set (processor, "compOff2", 1.0f);
            identicalUnit (processor);
            processor.prepareToPlay (48000.0, 512);
            juce::MidiBuffer midi;
            // Both channels, and both Mid and Side, are well over the threshold.
            for (int block = 0; block < 60; ++block)
            {
                juce::AudioBuffer<float> b (2, 512);
                for (int n = 0; n < 512; ++n)
                {
                    const auto x = static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (block * 512 + n) / 48000.0));
                    b.setSample (0, n, 0.5f * x);
                    b.setSample (1, n, 0.1f * x);
                }
                processor.processBlock (b, midi);
            }
            CHECK (processor.getGainReductionDb (0) > 4.0f);
            CHECK (processor.getGainReductionDb (1) == 0.0f);
            CHECK (processor.getGainReductionDb() == Catch::Approx (processor.getGainReductionDb (0)));
            // The control link leaves the other channel's switch alone.
            CHECK (parameter (processor, "compOff")->getValue() == 0.0f);
        }
}

TEST_CASE ("An OFF channel passes at its own gain and leaves the stereo link", "[comp-off][link]")
{
    // Linked, the loud right channel OFF: it passes untouched, and no longer ducks the quiet left.
    const auto linked = [] (bool rightOff, float threshold, float mode = 0.0f)
    {
        return render ([=] (PluginProcessor& p)
        {
            stagesOut (p);
            set (p, "threshold", threshold);
            set (p, "channelMode", mode);
            set (p, "compOff2", rightOff ? 1.0f : 0.0f);
        }, 0.01f, 0.5f, 60);
    };
    const auto open = linked (false, 0.0f), on = linked (false, -30.0f), off = linked (true, -30.0f), alone = linked (false, -30.0f, 1.0f);
    CHECK (juce::Decibels::gainToDecibels (on.getRMSLevel (0, 20000, 8000) / open.getRMSLevel (0, 20000, 8000)) < -4.0f);
    // The left is exactly what Unlinked gives it: its own signal's compression alone.
    CHECK (largestDifference (off, alone, 0, 0) <= 0.0f);
    CHECK (largestDifference (off, open, 1) < 1.0e-6f);
}

TEST_CASE ("Switching compression OFF and back on fades without a click", "[comp-off]")
{
    constexpr int offBlock = 60, onBlock = 120;
    for (bool analog : { true, false })
    {
        CAPTURE (analog);
        const auto run = [analog] (bool switched)
        {
            return render ([analog] (PluginProcessor& p)
            {
                if (! analog) useDigitalDetector (p);
                set (p, "threshold", -30.0f);
                set (p, "channelMode", 1.0f);
                identicalUnit (p);
            }, 0.4f, 0.4f, 188, [switched] (PluginProcessor& p, int block)
            {
                if (switched && block == offBlock) set (p, "compOff", 1.0f);
                if (switched && block == onBlock) set (p, "compOff", 0.0f);
            });
        };
        const auto steady = run (false), switched = run (true);
        const auto uncompressed = largestStep (switched, 0, 90 * 512, 110 * 512);
        // Louder while OFF, and no step beyond that level's own slope at either switch.
        CHECK (uncompressed > 1.5f * largestStep (steady, 0, 90 * 512, 110 * 512));
        CHECK (largestStep (switched, 0, (offBlock - 2) * 512, (offBlock + 8) * 512) < 1.02f * uncompressed);
        CHECK (largestStep (switched, 0, (onBlock - 2) * 512, (onBlock + 8) * 512) < 1.02f * uncompressed);
        // The detector kept running: 40 ms after switching on the channel is where it would have been.
        const auto back = onBlock * 512 + 2048;
        CHECK (largestDifference (steady, switched, 0, back) < 0.005f);
        CHECK (largestDifference (steady, switched, 1, 0) <= 0.0f);
    }
}

TEST_CASE ("Comp Mix blends the compressor with its clean input", "[comp-mix]")
{
    const auto mixed = [] (float percent, bool gainTube)
    {
        return render ([=] (PluginProcessor& p)
        {
            stagesOut (p);
            if (gainTube) set (p, "gainTubeOut", 0.0f);
            set (p, "threshold", -30.0f);
            set (p, "input", 6.0f);
            set (p, "makeup", 8.0f);
            set (p, "compMix", percent);
        }, 0.3f, 0.2f, 60);
    };
    const auto clean = render ([] (PluginProcessor& p) { stagesOut (p); set (p, "threshold", 0.0f); }, 0.3f, 0.2f, 60);
    for (bool gainTube : { true, false })
    {
        CAPTURE (gainTube);
        const auto none = mixed (0.0f, gainTube), half = mixed (50.0f, gainTube), full = mixed (100.0f, gainTube);
        for (int ch = 0; ch < 2; ++ch)
        {
            // 0 %: no compression, Input Level, Makeup or gain tube colour at all.
            CHECK (largestDifference (none, clean, ch) < 1.0e-6f);
            CHECK (largestDifference (full, clean, ch) > 0.02f);
            // 50 %: exactly the average, so the two are aligned and nothing combs.
            float error = 0;
            for (int i = 4096; i < half.getNumSamples(); ++i)
                error = std::max (error, std::abs (half.getSample (ch, i) - 0.5f * (none.getSample (ch, i) + full.getSample (ch, i))));
            CHECK (error < 1.0e-6f);
        }
    }
}

TEST_CASE ("Sessions before the compression switches and Comp Mix sound the same", "[comp-off][comp-mix][state]")
{
    PluginProcessor processor;
    set (processor, "threshold", -30.0f);
    // What the panel saved while these controls did nothing.
    processor.setPanelSetting ("compMix", 0.25);
    processor.setPanelSetting ("compressionOff1", true);
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    auto tree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize())));
    for (const auto* id : { "compOff", "compOff2", "compMix" }) tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);

    PluginProcessor older;
    set (older, "compOff2", 1.0f);
    set (older, "compMix", 40.0f);
    older.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    const auto values = older.readParameters();
    CHECK (values.thresholdDb == Catch::Approx (-30.0f));
    CHECK_FALSE (values.off[0]);
    CHECK_FALSE (values.off[1]);
    CHECK (values.mixPercent == Catch::Approx (100.0f));
}
