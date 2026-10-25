#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <functional>

// L/R channels as separate hardware (owner decisions 2026-10-24, docs/ChannelMismatch.md).
namespace
{
void set (PluginProcessor& processor, const char* id, float value)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (value));
}
UnitVoicing::Values unit (float amount, float number)
{
    UnitVoicing::Values v;
    v[UnitVoicing::amount] = amount;
    v[UnitVoicing::unitNumber] = number;
    return v;
}
// A mono 1 kHz sine through the plugin (threshold -24 dBFS, about 10 dB of GR at
// -8 dBFS); returns the whole output.
juce::AudioBuffer<float> render (UnitVoicing::Values voicing, double levelDb = -8.0, float threshold = -24.0f,
    std::function<void (PluginProcessor&, int)> during = {})
{
    PluginProcessor processor;
    set (processor, "threshold", threshold);
    processor.getUnitVoicing().setCurrent (voicing);
    processor.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> out (2, 512 * 188); // About 2 s, whole blocks.
    for (int start = 0; start < out.getNumSamples(); start += 512)
    {
        if (during) during (processor, start);
        juce::AudioBuffer<float> block (2, 512);
        for (int n = 0; n < 512; ++n)
        {
            const auto x = static_cast<float> (std::pow (10.0, levelDb / 20.0) * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (start + n) / 48000.0));
            block.setSample (0, n, x);
            block.setSample (1, n, x);
        }
        processor.processBlock (block, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, start, block, ch, 0, 512);
    }
    return out;
}
double channelDifferenceDb (const juce::AudioBuffer<float>& out)
{
    return juce::Decibels::gainToDecibels (out.getRMSLevel (0, 48000, 48000) / out.getRMSLevel (1, 48000, 48000));
}
}

TEST_CASE ("Unit parts are reproducible, scaled by Amount and exactly nominal at 0", "[unit][tolerance]")
{
    const auto nominal = UnitTolerance::channelsFor (7, 0.0);
    for (const auto& c : nominal) CHECK (UnitTolerance::same (c, UnitTolerance::Channel {}));
    const auto a = UnitTolerance::channelsFor (7, 0.25), again = UnitTolerance::channelsFor (7, 0.25);
    for (std::size_t ch = 0; ch < 2; ++ch) CHECK (UnitTolerance::same (a[ch], again[ch]));
    CHECK_FALSE (UnitTolerance::same (a[0], a[1]));
    CHECK_FALSE (UnitTolerance::same (a[0], UnitTolerance::channelsFor (8, 0.25)[0]));
    // Deviations scale with Amount and stay within 3 sigma.
    const auto full = UnitTolerance::channelsFor (7, 1.0);
    CHECK (full[0].gainTubeGrid == Catch::Approx (4.0 * a[0].gainTubeGrid));
    CHECK (full[1].followerCurrent - 1 == Catch::Approx (4.0 * (a[1].followerCurrent - 1)));
    for (int number = 1; number <= 1000; ++number)
        for (const auto& c : UnitTolerance::channelsFor (number, 1.0))
        {
            CHECK (std::abs (c.gainTubeGrid) <= 3.0 * UnitTolerance::Spread::gainTubeGrid + 1.0e-12);
            CHECK (std::abs (c.sidechain - 1) <= 3.0 * UnitTolerance::Spread::sidechain + 1.0e-12);
        }
}

TEST_CASE ("Amount 0 is two identical channels; a matched pair tracks within a fraction of a dB", "[unit][audio]")
{
    // Everything in at the defaults, mono in.
    const auto identical = render (unit (0.0f, 1.0f));
    CHECK (std::memcmp (identical.getReadPointer (0), identical.getReadPointer (1), sizeof (float) * static_cast<std::size_t> (identical.getNumSamples())) == 0);
    // The default matched pair: trimmed at rest, a little apart under gain reduction
    // (60 units measured: 0.13 dB median, 0.32 dB at most at 10 dB of GR).
    const auto matched = render ({});
    const auto underGr = std::abs (channelDifferenceDb (matched));
    const auto atRest = std::abs (channelDifferenceDb (render ({}, -18.0, 0.0f)));
    CAPTURE (underGr, atRest);
    CHECK (atRest < 0.01);
    CHECK (underGr > 0.01);
    CHECK (underGr < 0.5);
    // Stock parts spread further.
    CHECK (std::abs (channelDifferenceDb (render (unit (100.0f, 1.0f)))) > 2.0 * underGr);
}

TEST_CASE ("A unit sounds the same every time and differs from another unit", "[unit][audio]")
{
    const auto first = render (unit (25.0f, 42.0f)), again = render (unit (25.0f, 42.0f)), other = render (unit (25.0f, 43.0f));
    for (int ch = 0; ch < 2; ++ch)
    {
        CHECK (std::memcmp (first.getReadPointer (ch), again.getReadPointer (ch), sizeof (float) * static_cast<std::size_t> (first.getNumSamples())) == 0);
        CHECK (std::memcmp (first.getReadPointer (ch), other.getReadPointer (ch), sizeof (float) * static_cast<std::size_t> (first.getNumSamples())) != 0);
    }
}

TEST_CASE ("Changing the unit while playing crossfades without a step", "[unit][smoothing]")
{
    const auto steady = render (unit (25.0f, 1.0f));
    const auto changed = render (unit (25.0f, 1.0f), -8.0, -24.0f, [] (PluginProcessor& p, int start)
    {
        if (start == 48000) p.getUnitVoicing().setCurrent (unit (100.0f, 500.0f));
    });
    float largest = 0, reference = 0;
    for (int i = 24000; i < changed.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
        {
            largest = std::max (largest, std::abs (changed.getSample (ch, i) - changed.getSample (ch, i - 1)));
            reference = std::max (reference, std::abs (steady.getSample (ch, i) - steady.getSample (ch, i - 1)));
        }
    CAPTURE (largest, reference);
    CHECK (largest < 1.1f * reference);
}

TEST_CASE ("Unit workbench defaults, round-trips, older sessions keep identical channels, and New unit", "[unit][state][editor]")
{
    PluginProcessor processor;
    const auto defaults = processor.getUnitVoicing().readAudio().voicing;
    CHECK (UnitVoicing::dspValue (defaults, UnitVoicing::amount) == Catch::Approx (25.0));
    CHECK (UnitVoicing::dspValue (defaults, UnitVoicing::unitNumber) == Catch::Approx (1.0));
    processor.getUnitVoicing().setCurrent (unit (60.0f, 321.0f));
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (UnitVoicing::equal (restored.getUnitVoicing().readAudio().voicing, unit (60.0f, 321.0f)));
    // A session from before the Unit stage keeps two identical channels.
    auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize()));
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.removeChild (tree.getChildWithName ("UNIT_VOICING"), nullptr);
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);
    PluginProcessor older;
    older.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (UnitVoicing::dspValue (older.getUnitVoicing().readAudio().voicing, UnitVoicing::amount) == Catch::Approx (0.0).margin (0.0));
    CHECK (juce::JSON::parse (processor.exportUnitVoicing())["unit"].toString().isNotEmpty());
    // The editor's sixth stage, with New unit.
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* stage = dynamic_cast<juce::Button*> (editor->findChildWithID ("voicingStageUnit"));
    auto* panel = editor->findChildWithID ("unitVoicingPanel");
    REQUIRE (stage != nullptr);
    REQUIRE (panel != nullptr);
    stage->onClick();
    CHECK (panel->isVisible());
    auto* newUnit = dynamic_cast<juce::Button*> (panel->findChildWithID ("voicingNewUnit"));
    REQUIRE (newUnit != nullptr);
    CHECK (newUnit->isVisible());
    bool changed = false;
    for (int attempt = 0; attempt < 5 && ! changed; ++attempt)
    {
        newUnit->onClick();
        changed = UnitVoicing::dspValue (processor.getUnitVoicing().readAudio().voicing, UnitVoicing::unitNumber) < 320.5
               || UnitVoicing::dspValue (processor.getUnitVoicing().readAudio().voicing, UnitVoicing::unitNumber) > 321.5;
    }
    CHECK (changed);
    CHECK (UnitVoicing::dspValue (processor.getUnitVoicing().readAudio().voicing, UnitVoicing::amount) == Catch::Approx (60.0));
    for (auto* child : panel->getChildren())
        if (child->isVisible())
            CHECK (panel->getLocalBounds().contains (child->getBounds()));
}
