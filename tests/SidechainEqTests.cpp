#include <CompressorParameters.h>
#include <LevelHistory.h>
#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dsp/SidechainEqFilter.h>

namespace
{
constexpr auto twoPi = juce::MathConstants<double>::twoPi;

juce::RangedAudioParameter& parameter (PluginProcessor& processor, const juce::String& id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
            return *ranged;
    FAIL ("No parameter " << id);
    throw std::runtime_error ("unreachable");
}

void set (PluginProcessor& processor, const juce::String& id, float value)
{
    auto& p = parameter (processor, id);
    p.setValueNotifyingHost (p.convertTo0to1 (value));
}

float get (PluginProcessor& processor, const juce::String& id)
{
    auto& p = parameter (processor, id);
    return p.convertFrom0to1 (p.getValue());
}

SidechainEq::Settings flat()
{
    auto settings = SidechainEq::defaults;
    for (auto& band : settings) band.on = false;
    return settings;
}

// A sine's level through the filter once it has settled, in dB.
double measured (SidechainEqFilter& filter, double frequency, double rate)
{
    const auto settle = static_cast<int> (rate * 0.4), length = static_cast<int> (rate * 0.2);
    auto energyIn = 0.0, energyOut = 0.0;
    for (int n = 0; n < settle + length; ++n)
    {
        const auto x = std::sin (twoPi * frequency * n / rate), y = filter.processSample (x);
        if (n < settle) continue;
        energyIn += x * x;
        energyOut += y * y;
    }
    return 10.0 * std::log10 (energyOut / energyIn);
}

// Plays a steady tone and returns each channel's gain reduction at the end.
std::array<float, 2> reductionAfter (PluginProcessor& processor, double frequency, float level = 0.3f, int blocks = 200)
{
    juce::MidiBuffer midi;
    static double phase = 0.0;
    for (int block = 0; block < blocks; ++block)
    {
        juce::AudioBuffer<float> buffer (2, 256);
        for (int n = 0; n < 256; ++n, phase += twoPi * frequency / 48000.0)
            for (int ch = 0; ch < 2; ++ch) buffer.setSample (ch, n, level * static_cast<float> (std::sin (phase)));
        processor.processBlock (buffer, midi);
    }
    return { processor.getGainReductionDb (0), processor.getGainReductionDb (1) };
}
}

TEST_CASE ("The sidechain EQ's bands are the specified filters", "[sidechain][eq]")
{
    for (const auto rate : { 44100.0, 192000.0 })
        for (const auto& [band, spec, frequency, expected] : std::vector<std::tuple<std::size_t, SidechainEq::Band, double, double>> {
                 { 0, { true, SidechainEq::peak, 100.0f, 0.0f, 0.7071f }, 100.0, -3.01 },
                 { 0, { true, SidechainEq::peak, 200.0f, 0.0f, 0.7071f }, 50.0, -24.1 },
                 { 7, { true, SidechainEq::peak, 1000.0f, 0.0f, 0.7071f }, 1000.0, -3.01 },
                 { 7, { true, SidechainEq::peak, 1000.0f, 0.0f, 0.7071f }, 100.0, 0.0 },
                 { 3, { true, SidechainEq::peak, 1000.0f, 6.0f, 1.0f }, 1000.0, 6.0 },
                 { 3, { true, SidechainEq::peak, 1000.0f, -9.0f, 4.0f }, 1000.0, -9.0 },
                 { 1, { true, SidechainEq::lowShelf, 400.0f, 8.0f, 0.7071f }, 400.0, 4.0 },
                 { 1, { true, SidechainEq::lowShelf, 400.0f, 8.0f, 0.7071f }, 40.0, 8.0 },
                 { 6, { true, SidechainEq::highShelf, 1000.0f, -6.0f, 0.7071f }, 10000.0, -6.0 } })
        {
            CAPTURE (rate, band, spec.shape, spec.frequencyHz, frequency);
            auto settings = flat();
            settings[band] = spec;
            SidechainEqFilter filter;
            filter.prepare (rate);
            filter.set (settings);
            CHECK (filter.activeBands() == 1);
            CHECK (measured (filter, frequency, rate) == Catch::Approx (expected).margin (0.12));
            // The panel's curve is the same filter.
            CHECK (SidechainEqFilter::decibelsAt (SidechainEqFilter::design (band, spec, rate), frequency, rate) == Catch::Approx (expected).margin (0.12));
        }
}

TEST_CASE ("A flat sidechain EQ is exact and does no work", "[sidechain][eq]")
{
    SidechainEqFilter filter;
    filter.prepare (48000.0);
    filter.set (SidechainEq::defaults); // Six bands on, at 0 dB.
    CHECK (filter.activeBands() == 0);
    juce::Random random (4);
    for (int n = 0; n < 1000; ++n)
    {
        const auto x = random.nextDouble() * 2.0 - 1.0;
        REQUIRE (juce::exactlyEqual (filter.processSample (x), x));
    }
}

TEST_CASE ("Sidechain EQ changes glide, settle exactly and stay bounded", "[sidechain][eq]")
{
    for (const auto rate : { 44100.0, 768000.0 })
    {
        CAPTURE (rate);
        SidechainEqFilter moving, still;
        moving.prepare (rate);
        still.prepare (rate);
        juce::Random random (11);
        auto settings = SidechainEq::defaults;
        moving.set (settings);
        auto loudest = 0.0, biggestStep = 0.0, previous = 0.0;
        const auto glide = juce::roundToInt (SidechainEqFilter::glideSeconds * rate);
        for (int change = 0; change < 60; ++change)
        {
            auto& band = settings[static_cast<std::size_t> (random.nextInt (8))];
            band = { random.nextInt (4) != 0, random.nextInt (3), 20.0f * std::pow (1000.0f, random.nextFloat()),
                random.nextFloat() * 24.0f - 12.0f, 0.1f * std::pow (50.0f, random.nextFloat()) };
            moving.set (settings);
            // Changes also land in the middle of a glide.
            for (int n = 0; n < glide / 3 + random.nextInt (glide); ++n)
            {
                const auto y = moving.processSample (0.1 * std::sin (twoPi * 300.0 * n / rate));
                REQUIRE (std::isfinite (y));
                loudest = std::max (loudest, std::abs (y));
            }
        }
        CHECK (loudest < 40.0); // Eight stacked +12 dB bands come to far more.
        for (int n = 0; n < juce::roundToInt (rate * 3.0); ++n) (void) moving.processSample (0.0); // Rings out.
        moving.set (settings); // As every block does.
        still.set (settings);
        CHECK (moving.activeBands() == still.activeBands());

        // Dragging a band on a steady tone never jumps.
        SidechainEqFilter dragged;
        dragged.prepare (rate);
        settings = flat();
        settings[3] = { true, SidechainEq::peak, 1000.0f, 0.0f, 1.0f };
        dragged.set (settings);
        for (int n = 0; n < glide * 20; ++n)
        {
            if (n == glide * 10)
            {
                settings[3].gainDb = 12.0f;
                dragged.set (settings);
            }
            const auto y = dragged.processSample (std::sin (twoPi * 1000.0 * n / rate));
            if (n > 0) biggestStep = std::max (biggestStep, std::abs (y - previous));
            previous = y;
        }
        CHECK (biggestStep < 4.1 * twoPi * 1000.0 / rate); // +12 dB's own steepest slope.
    }
}

TEST_CASE ("Switching a sidechain EQ band never bursts above its own settings", "[sidechain][eq]")
{
    // The detector would take a burst for a peak and compress it.
    using Band = SidechainEq::Band;
    const std::vector<std::tuple<std::size_t, Band, Band>> changes {
        { 7, { false, 1, 100.0f, 0.0f, 0.71f }, { true, 1, 100.0f, 0.0f, 0.71f } },
        { 7, { true, 1, 1000.0f, 0.0f, 0.71f }, { false, 1, 1000.0f, 0.0f, 0.71f } },
        { 7, { true, 1, 100.0f, 0.0f, 0.71f }, { true, 1, 12000.0f, 0.0f, 0.71f } },
        { 0, { false, 1, 200.0f, 0.0f, 0.71f }, { true, 1, 200.0f, 0.0f, 0.71f } },
        { 0, { true, 1, 40.0f, 0.0f, 0.71f }, { true, 1, 4000.0f, 0.0f, 0.71f } },
        { 1, { false, 1, 100.0f, 12.0f, 1.0f }, { true, 1, 100.0f, 12.0f, 1.0f } },
        { 1, { true, 1, 100.0f, 12.0f, 1.0f }, { true, 1, 5000.0f, 12.0f, 1.0f } },
        { 1, { true, 0, 100.0f, 12.0f, 0.71f }, { true, 2, 5000.0f, -12.0f, 0.71f } },
        { 1, { true, 1, 300.0f, -12.0f, 4.0f }, { true, 1, 300.0f, 12.0f, 1.0f } },
        // Letting go of a sharp boost that has built up on the tone itself.
        { 1, { true, 1, 60.0f, 12.0f, 10.0f }, { true, 1, 60.0f, 12.0f, 1.0f } },
        { 1, { true, 1, 200.0f, 12.0f, 10.0f }, { true, 1, 200.0f, 12.0f, 0.1f } },
        { 1, { true, 1, 200.0f, 12.0f, 10.0f }, { false, 1, 200.0f, 12.0f, 10.0f } } };
    for (const auto rate : { 44100.0, 192000.0 })
        for (std::size_t i = 0; i < changes.size(); ++i)
            for (const auto tone : { 60.0, 200.0, 600.0, 1500.0, 3000.0, 6000.0 })
            {
                CAPTURE (rate, i, tone);
                const auto& [band, before, after] = changes[i];
                auto settings = flat();
                settings[band] = before;
                SidechainEqFilter filter;
                filter.prepare (rate);
                filter.set (settings);
                const auto change = static_cast<int> (rate * 0.2);
                auto loudest = 0.0;
                for (int n = 0; n < 2 * change; ++n)
                {
                    if (n == change)
                    {
                        settings[band] = after;
                        filter.set (settings);
                    }
                    const auto y = std::abs (filter.processSample (std::sin (twoPi * tone * n / rate)));
                    if (n >= change) loudest = std::max (loudest, y);
                }
                // A tone may pass the band's own peak on the way, and no more than that.
                const auto most = [] (const Band& b) { return b.on ? juce::Decibels::decibelsToGain (std::max (0.0, static_cast<double> (b.gainDb))) : 1.0; };
                CHECK (juce::Decibels::gainToDecibels (loudest / std::max (most (before), most (after))) < 1.0);
            }
}

TEST_CASE ("USER applies each channel's EQ to detection alone", "[sidechain][eq]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    set (processor, "threshold", -30.0f);
    set (processor, "threshold2", -30.0f);
    set (processor, "channelMode", 1.0f); // L/R Unlinked.
    set (processor, CompressorParameters::controlLinkId, 0.0f);
    processor.prepareToPlay (48000.0, 256);
    const auto unfiltered = reductionAfter (processor, 100.0);
    REQUIRE (unfiltered[0] > 3.0f);

    // Set but not chosen: nothing changes.
    set (processor, SidechainEq::parameterId (0, 0, SidechainEq::on), 1.0f);
    set (processor, SidechainEq::parameterId (0, 0, SidechainEq::frequency), 2000.0f);
    CHECK (reductionAfter (processor, 100.0)[0] == Catch::Approx (unfiltered[0]).margin (0.05));

    processor.setSidechainFilter (0, SidechainEq::userMode);
    CHECK (processor.getSidechainFilter (0) == SidechainEq::userMode);
    auto now = reductionAfter (processor, 100.0, 0.3f, 1200);
    CHECK (now[0] < 0.1f); // 2 kHz high-pass: the 100 Hz tone no longer reaches it.
    CHECK (now[1] == Catch::Approx (unfiltered[1]).margin (0.1));

    // Linked, the right channel uses the same EQ once its Filter is on USER too.
    processor.setSidechainFilter (1, SidechainEq::userMode);
    CHECK (reductionAfter (processor, 100.0, 0.3f, 1200)[1] < 0.1f);
    // Unlinked, both keep it until one is changed.
    processor.setSidechainEqLinked (false, 0);
    CHECK (get (processor, SidechainEq::parameterId (1, 0, SidechainEq::frequency)) == Catch::Approx (2000.0f).margin (1.0f));
    CHECK (reductionAfter (processor, 100.0)[1] < 0.1f);
    set (processor, SidechainEq::parameterId (1, 0, SidechainEq::on), 0.0f);
    now = reductionAfter (processor, 100.0, 0.3f, 600);
    CHECK (now[0] < 0.1f);
    CHECK (now[1] == Catch::Approx (unfiltered[1]).margin (0.1));

    // Linking from R/S gives both the one on screen, its Filter position included.
    processor.setSidechainFilter (1, 3);
    processor.setSidechainEqLinked (true, 1);
    CHECK (get (processor, SidechainEq::parameterId (0, 0, SidechainEq::on)) < 0.5f);
    CHECK (processor.getSidechainFilter (0) == 3);
    CHECK (get (processor, SidechainEq::linkId) > 0.5f);
}

TEST_CASE ("USER keeps old sessions' and automation's Filter choices", "[sidechain][eq][state]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    // A host replays automation as 0 to 1 across the seven recorded choices.
    for (int choice = 0; choice < 7; ++choice)
    {
        parameter (processor, "scFilter").setValueNotifyingHost (static_cast<float> (choice) / 6.0f);
        CHECK (processor.getSidechainFilter (0) == choice);
    }
    // USER lies over the choice, and leaving it by the knob goes straight to the new one.
    processor.setSidechainFilter (0, SidechainEq::userMode);
    CHECK (get (processor, "scFilter") == Catch::Approx (6.0f));
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (restored.getSidechainFilter (0) == SidechainEq::userMode);
    processor.setSidechainFilter (0, 2);
    CHECK (processor.getSidechainFilter (0) == 2);

    // A session from before USER: its state has none of these settings.
    auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize()));
    REQUIRE (xml != nullptr);
    for (auto* child = xml->getFirstChildElement(); child != nullptr;)
    {
        auto* next = child->getNextElement();
        const auto id = child->getStringAttribute ("id");
        if (id.startsWith ("scEq") || id.startsWith ("scUser")) xml->removeChildElement (child, true);
        child = next;
    }
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    restored.setStateInformation (old.getData(), static_cast<int> (old.getSize()));
    CHECK (restored.getSidechainFilter (0) == 6);
    CHECK (get (restored, SidechainEq::linkId) > 0.5f);
}

TEST_CASE ("Control Link moves both Filter knobs to USER and back", "[sidechain][eq][controllink]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    const auto settle = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (120); };
    processor.setSidechainFilter (0, SidechainEq::userMode);
    CHECK (processor.readParameters().second.scFilterMode == SidechainEq::userMode); // At once, for the audio.
    settle();
    CHECK (processor.getSidechainFilter (1) == SidechainEq::userMode);
    processor.setSidechainFilter (1, 4);
    settle();
    CHECK (processor.getSidechainFilter (0) == 4);

    // Channels linked with different filters: off USER again, both land on the one chosen.
    set (processor, CompressorParameters::controlLinkId, 0.0f);
    processor.setSidechainFilter (0, 2);
    processor.setSidechainFilter (1, 6);
    settle();
    set (processor, CompressorParameters::controlLinkId, 1.0f);
    processor.setSidechainFilter (1, SidechainEq::userMode);
    settle();
    processor.setSidechainFilter (1, 6);
    settle();
    CHECK (processor.getSidechainFilter (0) == 6);
    CHECK (processor.getSidechainFilter (1) == 6);
}

TEST_CASE ("The visualizer's history follows the levels, and Mid and Side in M/S", "[visualizer]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    set (processor, "threshold", -30.0f);
    processor.prepareToPlay (48000.0, 512);
    const auto& history = processor.getLevelHistory();
    CHECK (history.count() == 0);
    juce::MidiBuffer midi;
    const auto play = [&] (float left, float right, int blocks, int size)
    {
        for (int block = 0; block < blocks; ++block)
        {
            juce::AudioBuffer<float> buffer (2, size);
            for (int n = 0; n < size; ++n)
            {
                const auto s = static_cast<float> (std::sin (twoPi * 1000.0 * n / 48000.0));
                buffer.setSample (0, n, left * s);
                buffer.setSample (1, n, right * s);
            }
            processor.processBlock (buffer, midi);
        }
    };
    play (0.5f, 0.25f, 94, 512); // One second, near enough.
    CHECK (static_cast<double> (history.count()) == Catch::Approx (38.0).margin (1.0));
    auto last = history.read (history.count() - 1);
    CHECK (last.input[0] == Catch::Approx (0.5f).margin (0.01));
    CHECK (last.input[1] == Catch::Approx (0.25f).margin (0.01));
    CHECK (last.output[0] < last.input[0]);
    CHECK (last.output[0] > 0.0f);
    CHECK (last.reductionDb[0] > 3.0f);

    set (processor, "channelMode", 4.0f); // M/S Unlinked: M = (L + R) / 2, S = (R - L) / 2.
    play (0.5f, 0.25f, 40, 512);
    last = history.read (history.count() - 1);
    CHECK (last.input[0] == Catch::Approx (0.375f).margin (0.01));
    CHECK (last.input[1] == Catch::Approx (0.125f).margin (0.01));
}

TEST_CASE ("Blocks longer than a moment fill each one they cover", "[visualizer]")
{
    LevelHistory history;
    history.prepare (38000.0); // 1000 samples a moment.
    history.add (2500, { { 0.5f, 0.5f }, { 0.25f, 0.25f }, { 6.0f, 6.0f } });
    REQUIRE (history.count() == 2);
    CHECK (history.read (1).input[0] == Catch::Approx (0.5f));
    history.add (400, { { 0.1f, 0.9f }, {}, {} });
    CHECK (history.count() == 2);
    history.add (100, {});
    REQUIRE (history.count() == 3);
    CHECK (history.read (2).input[0] == Catch::Approx (0.5f)); // The long block's last half moment.
    CHECK (history.read (2).input[1] == Catch::Approx (0.9f));
    history.add (1000, {});
    CHECK (history.read (3).input[0] == Catch::Approx (0.0f));
}
