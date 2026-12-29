#include <BaParameters.h>
#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// DC Threshold (owner decisions 2026-12-29, docs/DcThreshold.md): the sidechain's bias.
namespace
{
constexpr double rate = 96000.0;

juce::RangedAudioParameter* parameter (PluginProcessor& processor, const juce::String& id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
            return ranged;
    return nullptr;
}
void set (PluginProcessor& processor, const juce::String& id, float value)
{
    auto* p = parameter (processor, id);
    REQUIRE (p != nullptr);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}
float get (PluginProcessor& processor, const juce::String& id)
{
    auto* p = parameter (processor, id);
    REQUIRE (p != nullptr);
    return p->convertFrom0to1 (p->getValue());
}

struct Setup
{
    bool analog = true;
    float dial = 5.0f, thresholdDb = -20.0f, calibrationDb = 0.0f, attackMs = 5.0f;
    double sidechainGainDb = 0.0;
    CompressorParameters::Values values() const
    {
        CompressorParameters::Values v;
        v.thresholdDb = thresholdDb;
        v.fbffPercent = analog ? 0.0f : 100.0f; // Each detector's own home.
        v.calibrationDb = calibrationDb;
        v.attackMs = attackMs;
        v.dcThreshold = dial;
        return v;
    }
};

// The compressor alone with a 1 kHz tone at that level on both channels.
struct Tone
{
    explicit Tone (const Setup& setup)
    {
        compressor.prepare (rate, setup.values());
        compressor.setDetector ({ setup.analog, setup.sidechainGainDb });
    }
    // One sample; returns its output.
    float next (double levelDb)
    {
        const auto x = static_cast<float> (std::pow (10.0, levelDb / 20.0) * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * n++ / rate));
        for (int ch = 0; ch < 2; ++ch) frame.setSample (ch, 0, x);
        compressor.process (frame, 2);
        return frame.getSample (0, 0);
    }
    StereoCompressor compressor;
    juce::AudioBuffer<float> frame { 2, 1 };
    int n = 0;
};

// The settled gain reduction, averaged over ten cycles.
double settled (const Setup& setup, double levelDb)
{
    Tone tone (setup);
    for (int i = 0; i < static_cast<int> (0.6 * rate); ++i) tone.next (levelDb);
    double sum = 0;
    for (int i = 0; i < 960; ++i)
    {
        tone.next (levelDb);
        sum += static_cast<double> (tone.compressor.getGainReductionDb());
    }
    return sum / 960;
}
// Input change over output change around `overDb` above where that dial starts compressing.
double ratio (Setup setup, double overDb)
{
    const auto start = static_cast<double> (setup.thresholdDb) + CompressorParameters::sidechainBias (setup.dial).thresholdShiftDb;
    const auto a = settled (setup, start + overDb - 1.0), b = settled (setup, start + overDb + 1.0);
    return 2.0 / (2.0 - (b - a));
}
}

TEST_CASE ("DC Threshold is a pair of controls appended last, at 5", "[dc-threshold][parameters]")
{
    PluginProcessor processor;
    const auto count = processor.getParameters().size();
    int index = count - 2;
    for (const auto* id : { "dcThreshold", "dcThreshold2" })
    {
        auto* p = parameter (processor, id);
        REQUIRE (p != nullptr);
        CHECK (processor.getParameters().indexOf (p) == index++);
        CHECK (p->getVersionHint() == 18);
        CHECK (get (processor, id) == Catch::Approx (5.0f));
        CHECK (p->getCurrentValueAsText() == "5.0");
        CHECK (p->getNormalisableRange().start == Catch::Approx (0.0f));
        CHECK (p->getNormalisableRange().end == Catch::Approx (10.0f));
    }
}

TEST_CASE ("At 5 DC Threshold changes nothing at all", "[dc-threshold]")
{
    // Exactly: the detector is set up with the numbers it had before the control existed.
    const auto none = CompressorParameters::sidechainBias (5.0f);
    CHECK (juce::exactlyEqual (none.thresholdShiftDb, 0.0));
    CHECK (juce::exactlyEqual (none.gainDb, 0.0));
    CHECK (juce::exactlyEqual (none.ratio, 4.0f));
    CHECK (juce::exactlyEqual (none.kneeDb, 6.0f));
    SoftKneeGainComputer plain, shaped;
    shaped.setShape (none.ratio, none.kneeDb);
    for (float level = -20.0f; level < 20.0f; level += 0.37f)
        CHECK (juce::exactlyEqual (plain.getGainReductionDb (level), shaped.getGainReductionDb (level)));
}

TEST_CASE ("Turning DC Threshold up raises the ratio and makes Threshold less sensitive", "[dc-threshold][curve]")
{
    for (const bool analog : { true, false })
    {
        double lastRatio = 0, lastReduction = 1000;
        for (const float dial : { 0.0f, 2.5f, 5.0f, 7.5f, 10.0f })
        {
            const auto r = ratio ({ .analog = analog, .dial = dial }, 6.0);
            const auto reduction = settled ({ .analog = analog, .dial = dial }, -14.0); // 6 dB over Threshold's own level.
            CAPTURE (analog, dial, r, reduction);
            CHECK (r > 1.2 * lastRatio);
            CHECK (reduction < lastReduction - 0.5);
            lastRatio = r;
            lastReduction = reduction;
        }
        // Gentle to limiting.
        CHECK (ratio ({ .analog = analog, .dial = 0.0f }, 6.0) < 2.0);
        CHECK (ratio ({ .analog = analog, .dial = 10.0f }, 6.0) > 5.0);
        // More Threshold makes up for it.
        CHECK (settled ({ .analog = analog, .dial = 10.0f, .thresholdDb = -30.0f }, -14.0) > settled ({ .analog = analog, .dial = 5.0f }, -14.0));
    }
}

TEST_CASE ("The knee is softer below 5 and harder above", "[dc-threshold][curve]")
{
    // The share of the reduction 6 dB over the start that is there already at the start.
    for (const bool analog : { true, false })
    {
        const auto knee = [analog] (float dial)
        {
            const Setup setup { .analog = analog, .dial = dial };
            const auto start = static_cast<double> (setup.thresholdDb) + CompressorParameters::sidechainBias (dial).thresholdShiftDb;
            return settled (setup, start) / settled (setup, start + 6.0);
        };
        const auto soft = knee (0.0f), middle = knee (5.0f), hard = knee (10.0f);
        CAPTURE (analog, soft, middle, hard);
        CHECK (soft > 1.5 * middle);
        CHECK (middle > 1.5 * hard);
    }
}

TEST_CASE ("With no signal the softest setting barely holds the gain down", "[dc-threshold]")
{
    // The diodes' contact potential: a little idle reduction once the bias is nearly gone.
    CHECK (settled ({ .dial = 0.0f }, -140.0) < 0.1);
    CHECK (settled ({ .dial = 0.0f, .thresholdDb = -40.0f }, -140.0) < 1.5);
    CHECK (settled ({ .dial = 5.0f, .thresholdDb = 0.0f }, -1.0) < 0.05);
}

TEST_CASE ("DC Threshold moves smoothly while audio plays", "[dc-threshold][smoothing]")
{
    // Automated end to end in blocks, against the same tone at a fixed setting: the gain
    // never moves faster than the detector's own attack lets it.
    for (const bool analog : { true, false })
    {
        const auto fastest = [analog] (bool moving)
        {
            Setup setup { .analog = analog, .dial = moving ? 10.0f : 5.0f };
            Tone tone (setup);
            float previous = 0, most = 0;
            for (int i = 0; i < static_cast<int> (1.2 * rate); ++i)
            {
                if (moving && i % 512 == 0)
                {
                    // The hardest case: straight from one end to the other, every 0.1 s.
                    setup.dial = (i / 9600) % 2 == 0 ? 10.0f : 0.0f;
                    tone.compressor.setParameters (setup.values());
                }
                tone.next (-8.0);
                const auto now = tone.compressor.getGainReductionDb();
                most = std::max (most, std::abs (now - previous));
                previous = now;
            }
            return most;
        };
        const auto moved = fastest (true), still = fastest (false); // Still: the tone's own onset.
        CAPTURE (analog, moved, still);
        CHECK (moved < 1.5f * still);
    }
}

TEST_CASE ("DC Threshold stays finite at every extreme", "[dc-threshold][safety]")
{
    for (const bool analog : { true, false })
        for (const float dial : { 0.0f, 10.0f })
            for (const float threshold : { -40.0f, 0.0f })
            {
                Tone tone ({ .analog = analog, .dial = dial, .thresholdDb = threshold, .calibrationDb = 24.0f, .attackMs = 0.2f, .sidechainGainDb = 12.0 });
                bool finite = true;
                float most = 0;
                for (int i = 0; i < static_cast<int> (0.3 * rate); ++i)
                {
                    const auto y = tone.next (12.0);
                    finite = finite && std::isfinite (y) && std::isfinite (tone.compressor.getGainReductionDb());
                    most = std::max (most, std::abs (y));
                }
                CAPTURE (analog, dial, threshold, most);
                CHECK (finite);
                CHECK (most < 4.1f); // Never above the tone itself.
            }
}

TEST_CASE ("The control link moves both DC Thresholds and keeps their difference", "[dc-threshold][controls]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor processor;
    set (processor, "dcThreshold", 7.0f);
    CHECK (processor.readParameters().second.dcThreshold == Catch::Approx (7.0f)); // At once in the audio.
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    CHECK (get (processor, "dcThreshold2") == Catch::Approx (7.0f)); // Then on the panel.
    set (processor, "controlLink", 0.0f);
    set (processor, "dcThreshold2", 4.0f);
    CHECK (processor.readParameters().dcThreshold == Catch::Approx (7.0f));
    CHECK (processor.readParameters().second.dcThreshold == Catch::Approx (4.0f));
    set (processor, "controlLink", 1.0f);
    set (processor, "dcThreshold", 9.0f);
    CHECK (processor.readParameters().second.dcThreshold == Catch::Approx (6.0f));
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    CHECK (get (processor, "dcThreshold2") == Catch::Approx (6.0f));

    // The session keeps both, and the difference.
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    PluginProcessor restored;
    restored.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (get (restored, "dcThreshold") == Catch::Approx (9.0f));
    CHECK (restored.readParameters().second.dcThreshold == Catch::Approx (6.0f));
}

TEST_CASE ("Sessions from before DC Threshold worked open at 5", "[dc-threshold][state]")
{
    PluginProcessor processor;
    set (processor, "threshold", -24.0f);
    // The knob was on the panel then without doing anything; where it was left is not a setting.
    processor.setPanelSetting ("dcThreshold", 0.9);
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize()));
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    for (const auto* id : { "dcThreshold", "dcThreshold2" })
        tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
    tree.getChildWithName ("CONTROL_LINK").removeProperty ("dcThreshold2", nullptr);
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);

    // Also into an instance where it was turned.
    PluginProcessor older;
    set (older, "controlLink", 0.0f);
    set (older, "dcThreshold", 9.0f);
    set (older, "dcThreshold2", 1.0f);
    older.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (get (older, "threshold") == Catch::Approx (-24.0f));
    CHECK (get (older, "dcThreshold") == Catch::Approx (5.0f));
    CHECK (get (older, "dcThreshold2") == Catch::Approx (5.0f));
    CHECK (older.readParameters().dcThreshold == Catch::Approx (5.0f));
    CHECK (older.readParameters().second.dcThreshold == Catch::Approx (5.0f));
}
