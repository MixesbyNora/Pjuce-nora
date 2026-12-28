#include "helpers/FullDrive.h"
#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <complex>
#include <cstring>

// AIR: the 6BA6 split-load bloom stage (owner decisions 2026-10-25, docs/Air.md).
namespace
{
constexpr double rate = 192000.0;
// A 4 kHz driver at driverDb (it warms the detector) plus -40 dBFS probes; returns
// each probe's (and the driver's) gain with AIR at airPercent against AIR off.
struct Response { std::vector<double> gainDb; double bloom = 0; };
Response respond (double driverDb, double airPercent, const std::vector<double>& probes)
{
    std::array<std::vector<float>, 2> outs;
    double bloom = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        AirStage stage;
        stage.prepare (rate);
        stage.setMix (pass == 0 ? 0.0 : airPercent, true);
        juce::AudioBuffer<float> block (2, 1024);
        for (int start = 0; start < static_cast<int> (rate); start += 1024)
        {
            for (int n = 0; n < 1024; ++n)
            {
                const auto t = (start + n) / rate;
                auto x = std::pow (10.0, driverDb / 20.0) * std::sin (2.0 * juce::MathConstants<double>::pi * 4000.0 * t);
                for (auto f : probes) x += 0.01 * std::sin (2.0 * juce::MathConstants<double>::pi * f * t);
                block.setSample (0, n, static_cast<float> (x));
                block.setSample (1, n, static_cast<float> (x));
            }
            stage.process (block, 2);
            if (start >= static_cast<int> (rate / 2))
                for (int n = 0; n < 1024; ++n) outs[static_cast<std::size_t> (pass)].push_back (block.getSample (0, n));
        }
        if (pass == 1) bloom = stage.getBloom (0);
    }
    const auto bin = [] (const std::vector<float>& y, double f)
    {
        std::complex<double> s;
        for (std::size_t n = 0; n < y.size(); ++n)
            s += static_cast<double> (y[n]) * std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * f * static_cast<double> (n) / rate);
        return std::abs (s);
    };
    Response r;
    r.bloom = bloom;
    for (auto f : probes) r.gainDb.push_back (20.0 * std::log10 (bin (outs[1], f) / bin (outs[0], f)));
    return r;
}
juce::RangedAudioParameter* parameter (PluginProcessor& processor, const char* id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
            return ranged;
    return nullptr;
}
}

TEST_CASE ("The 6BA6 fit follows the GE sheet", "[air][fit]")
{
    // p5 transconductance at screen 100 V (digitized) and the p2 class A1 point.
    const std::array<std::pair<double, double>, 6> points { { { -31, 11.0 }, { -23, 27.7 }, { -15, 82.8 }, { -9, 244.0 }, { -5, 622.0 }, { -3.5, 1112.0 } } };
    const auto tube = ModuleSpike::ge6ba6();
    for (const auto& [grid, microsiemens] : points)
        CHECK (ModuleSpike::pentodeCurrent (tube, grid).dVg * 1.0e6 == Catch::Approx (microsiemens).epsilon (0.05));
    const auto classA = ModuleSpike::pentodeCurrent (tube, -0.748);
    CHECK (classA.dVg * 1.0e6 == Catch::Approx (4400.0).epsilon (0.02));
    CHECK (classA.ia * 1.0e3 == Catch::Approx (11.0).epsilon (0.03));
    CHECK (ModuleSpike::pentodeCurrent (tube, -20.0).dVg * 1.0e6 == Catch::Approx (40.0).epsilon (0.05));
}

TEST_CASE ("AIR leaves the audio untouched at rest and when off", "[air]")
{
    // Off: bit for bit.
    AirStage stage;
    stage.prepare (rate);
    stage.setMix (0.0, true);
    juce::AudioBuffer<float> block (2, 512), original;
    for (int n = 0; n < 512; ++n)
        for (int ch = 0; ch < 2; ++ch) block.setSample (ch, n, 0.5f * static_cast<float> (std::sin (0.07 * n + ch)));
    original.makeCopyOf (block);
    stage.process (block, 2);
    for (int ch = 0; ch < 2; ++ch)
        CHECK (std::memcmp (block.getReadPointer (ch), original.getReadPointer (ch), 512 * sizeof (float)) == 0);
    // Below the bloom threshold, fully mixed in: the reference section cancels it.
    const auto quiet = respond (-60.0, 100.0, { 80.0, 1000.0, 15000.0 });
    for (auto gain : quiet.gainDb) CHECK (std::abs (gain) < 1.0e-5);
}

TEST_CASE ("Warmed, the air blooms, the mids dip, the high mids dip most and the lows lift", "[air][bloom]")
{
    const std::vector<double> probes { 80.0, 1000.0, 2500.0, 6000.0, 15000.0 };
    // Near full bloom (about 18 dB over the -24 dBFS threshold, presence-weighted).
    const auto full = respond (-6.0, 100.0, probes);
    CAPTURE (full.bloom, full.gainDb[0], full.gainDb[1], full.gainDb[2], full.gainDb[3], full.gainDb[4]);
    CHECK (full.bloom > 1.0);
    CHECK (full.gainDb[4] == Catch::Approx (6.2).margin (1.0)); // Air bloom 6 dB (a little past full).
    CHECK (full.gainDb[0] > 0.2);                                // Lows lift a hair.
    CHECK (full.gainDb[0] < 1.0);
    CHECK (full.gainDb[1] < -0.1);                               // Mids dip.
    CHECK (full.gainDb[1] > -1.0);
    CHECK (full.gainDb[2] < full.gainDb[1]);                     // High mids dip most.
    CHECK (full.gainDb[3] < full.gainDb[1]);
    // The air lift grows smoothly with level (an expander).
    double previous = 0.0;
    for (double level : { -24.0, -18.0, -12.0, -6.0 })
    {
        const auto lift = respond (level, 100.0, { 15000.0 }).gainDb[0];
        CAPTURE (level, lift);
        CHECK (lift > previous);
        previous = lift;
    }
    // AIR is a mix: half of it lifts less.
    const auto half = respond (-6.0, 50.0, { 15000.0 }).gainDb[0];
    CHECK (half > 0.3 * full.gainDb[4]);
    CHECK (half < 0.75 * full.gainDb[4]);
}

TEST_CASE ("AIR's bias moving leaves no thump", "[air][smoothing]")
{
    // A loud burst warms it, then silence: the balanced sections leave nothing behind.
    const auto run = [] (double airPercent)
    {
        AirStage stage;
        stage.prepare (rate);
        stage.setMix (airPercent, true);
        std::vector<float> out;
        juce::AudioBuffer<float> block (2, 1024);
        for (int start = 0; start < static_cast<int> (rate); start += 1024)
        {
            for (int n = 0; n < 1024; ++n)
            {
                const auto t = (start + n) / rate;
                const auto x = t < 0.3 ? 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 4000.0 * t) : 0.0;
                block.setSample (0, n, static_cast<float> (x));
                block.setSample (1, n, static_cast<float> (x));
            }
            stage.process (block, 2);
            for (int n = 0; n < 1024; ++n) out.push_back (block.getSample (0, n));
        }
        return out;
    };
    const auto air = run (100.0), dry = run (0.0);
    float after = 0;
    for (auto n = static_cast<std::size_t> (0.31 * rate); n < air.size(); ++n) after = std::max (after, std::abs (air[n] - dry[n]));
    CAPTURE (after);
    CHECK (after < 1.0e-3f);
}

TEST_CASE ("AIR is appended, its workbench round-trips, and automating it is smooth", "[air][parameters][state][editor]")
{
    PluginProcessor processor;
    auto* air = parameter (processor, "air");
    REQUIRE (air != nullptr);
    CHECK (air->getName (16) == "AIR");
    CHECK (processor.getParameters().indexOf (air) == processor.getParameters().size() - 82);
    CHECK (air->getVersionHint() == 13);
    CHECK (air->convertFrom0to1 (air->getDefaultValue()) == Catch::Approx (0.0f).margin (0.0));
    processor.getAirVoicing().setCurrent ({ 12000.0f, 8.0f, 1.0f, 0.5f, -30.0f });
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (AirVoicing::equal (restored.getAirVoicing().readAudio().voicing, { 12000.0f, 8.0f, 1.0f, 0.5f, -30.0f }));
    CHECK (juce::JSON::parse (processor.exportAirVoicing())["air"].toString().isNotEmpty());
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* stage = dynamic_cast<juce::Button*> (editor->findChildWithID ("voicingStageAir"));
    auto* panel = editor->findChildWithID ("airVoicingPanel");
    REQUIRE (stage != nullptr);
    REQUIRE (panel != nullptr);
    stage->onClick();
    CHECK (panel->isVisible());
    for (auto* child : panel->getChildren())
        if (child->isVisible())
            CHECK (panel->getLocalBounds().contains (child->getBounds()));
    // Sweeping AIR on a loud tone: no step beyond the steady signal's own.
    const auto render = [] (bool sweep)
    {
        PluginProcessor p;
        setFullDriveAndThreshold (p);
        p.prepareToPlay (48000.0, 512);
        juce::MidiBuffer midi;
        float largest = 0;
        float previous = 0;
        for (int b = 0; b < 120; ++b)
        {
            if (sweep) parameter (p, "air")->setValueNotifyingHost (static_cast<float> (b < 60 ? b : 120 - b) / 60.0f);
            juce::AudioBuffer<float> audio (2, 512);
            for (int n = 0; n < 512; ++n)
                for (int ch = 0; ch < 2; ++ch)
                    audio.setSample (ch, n, 0.5f * static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 3000.0 * (b * 512 + n) / 48000.0)));
            p.processBlock (audio, midi);
            for (int n = 0; n < 512; ++n)
            {
                if (b > 10) largest = std::max (largest, std::abs (audio.getSample (0, n) - previous));
                previous = audio.getSample (0, n);
            }
        }
        return largest;
    };
    const auto swept = render (true), steady = render (false);
    CAPTURE (swept, steady);
    CHECK (swept < 1.2f * steady);
}
