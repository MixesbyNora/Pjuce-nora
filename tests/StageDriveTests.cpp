#include "helpers/FullDrive.h"
#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <bit>
#include <complex>
#include <functional>

// Tube Drive and Xfrm Drive (owner decision 2026-12-26, docs/TubeStage.md): how hard
// the tubes and irons work, level-compensated. 50 % is the sound without the knobs.
namespace
{
constexpr double sampleRate = 48000.0;
constexpr int blockSize = 512;
using Setup = std::function<void (PluginProcessor&)>;
using During = std::function<void (PluginProcessor&, int)>;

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
// No compression, the gain tube out, and only the named stages in.
void only (PluginProcessor& p, std::initializer_list<const char*> stages)
{
    setFullDrive (p);
    set (p, "threshold", 0.0f);
    for (const auto* id : { "compOff", "compOff2", "gainTubeOut" }) set (p, id, 1.0f);
    for (const auto* id : { "ampTubeOut", "outputTubeOut", "inputXfrmOut", "xfrmOut" }) set (p, id, 1.0f);
    for (const auto* id : stages) set (p, id, 0.0f);
}
juce::AudioBuffer<float> render (const Setup& setup, double hz, float level, int blocks, const During& during = {})
{
    PluginProcessor processor;
    setup (processor);
    processor.prepareToPlay (sampleRate, blockSize);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> out (2, blockSize * blocks);
    for (int block = 0; block < blocks; ++block)
    {
        if (during) during (processor, block);
        juce::AudioBuffer<float> b (2, blockSize);
        for (int n = 0; n < blockSize; ++n)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, n, level * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * hz * (block * blockSize + n) / sampleRate)));
        processor.processBlock (b, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, block * blockSize, b, ch, 0, blockSize);
    }
    return out;
}
// Over the last second (whole periods at whole-number frequencies).
double harmonic (const juce::AudioBuffer<float>& x, double hz, int order)
{
    std::complex<double> sum;
    const auto count = static_cast<int> (sampleRate);
    for (int n = x.getNumSamples() - count; n < x.getNumSamples(); ++n)
        sum += static_cast<double> (x.getSample (0, n)) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * order * n / sampleRate);
    return 2.0 * std::abs (sum) / count;
}
// Everything but the fundamental, relative to it.
double distortion (const juce::AudioBuffer<float>& x, double hz)
{
    double power = 0;
    const auto count = static_cast<int> (sampleRate);
    for (int n = x.getNumSamples() - count; n < x.getNumSamples(); ++n) power += std::pow (static_cast<double> (x.getSample (0, n)), 2.0);
    const auto fundamental = std::pow (harmonic (x, hz, 1), 2.0) / 2;
    return std::sqrt (std::max (0.0, power / count - fundamental) / fundamental);
}
float difference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    float result = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i) result = std::max (result, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
    return result;
}
float sharpestBend (const juce::AudioBuffer<float>& a, int from, int to)
{
    float result = 0;
    for (int i = from + 1; i < to - 1; ++i)
        result = std::max (result, std::abs (a.getSample (0, i + 1) - 2 * a.getSample (0, i) + a.getSample (0, i - 1)));
    return result;
}
struct Stage { const char* knob; const char* stageOut; double hz; };
constexpr std::array stages { Stage { "tubeDrive", "ampTubeOut", 1000.0 }, Stage { "tubeDrive", "outputTubeOut", 1000.0 },
    Stage { "xfrmDrive", "inputXfrmOut", 50.0 }, Stage { "xfrmDrive", "xfrmOut", 50.0 } };
}

TEST_CASE ("Tube Drive and Xfrm Drive are appended last, at 0 %", "[stage-drive][parameters]")
{
    PluginProcessor processor;
    int index = processor.getParameters().size() - 79;
    for (const auto& spec : { BaParameters::tubeDrive, BaParameters::xfrmDrive })
    {
        auto* drive = parameter (processor, spec.id);
        REQUIRE (drive != nullptr);
        CHECK (drive->getName (32) == spec.name);
        CHECK (drive->getVersionHint() == 16);
        CHECK (drive->convertFrom0to1 (drive->getDefaultValue()) == Catch::Approx (0.0f).margin (1.0e-6));
        CHECK (processor.getParameters().indexOf (drive) == index++);
    }
    // 50 % adds exactly nothing, so it is bit for bit the sound without the knobs.
    CHECK (std::abs (BaParameters::stageDriveDb (50.0f)) <= 0.0);
    CHECK (BaParameters::stageDriveDb (0.0f) == Catch::Approx (-18.0));
    CHECK (BaParameters::stageDriveDb (100.0f) == Catch::Approx (18.0));
}

TEST_CASE ("Tube Drive distorts both tubes less below 50 % and more above", "[stage-drive]")
{
    for (const auto* stage : { "ampTubeOut", "outputTubeOut" })
    {
        double previous = 0;
        for (const float percent : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
        {
            const auto x = render ([&] (auto& p) { only (p, { stage }); set (p, "tubeDrive", percent); }, 1000.0, 0.25f, 120);
            const auto now = (harmonic (x, 1000.0, 2) + harmonic (x, 1000.0, 3)) / harmonic (x, 1000.0, 1);
            CAPTURE (stage, percent, previous, now);
            CHECK (now > 1.5 * previous);
            previous = now;
        }
    }
}

TEST_CASE ("Xfrm Drive saturates both irons less below 50 % and more above", "[stage-drive]")
{
    // On bass, where iron saturates. Below saturation a small hysteresis floor stays at
    // any drive (about 0.2 % here), so low drive is judged where 50 % does saturate.
    for (const auto* stage : { "inputXfrmOut", "xfrmOut" })
    {
        const auto at = [stage] (float percent, float level)
        {
            return distortion (render ([&] (auto& p) { only (p, { stage }); set (p, "xfrmDrive", percent); }, 40.0, level, 120), 40.0);
        };
        const auto middle = at (50.0f, 0.25f), top = at (100.0f, 0.25f);
        const auto loudLow = at (0.0f, 1.0f), loudMiddle = at (50.0f, 1.0f), loudHigh = at (75.0f, 1.0f);
        CAPTURE (stage, middle, top, loudLow, loudMiddle, loudHigh);
        CHECK (top > 4.0 * middle);
        CHECK (loudHigh > 1.5 * loudMiddle);
        CHECK (loudLow < 0.8 * loudMiddle);
    }
}

TEST_CASE ("Each drive leaves the other knob's stages and the gain tubes alone", "[stage-drive]")
{
    const auto run = [] (std::initializer_list<const char*> in, const char* knob, float percent)
    {
        return render ([&] (auto& p) { only (p, in); set (p, knob, percent); }, 80.0, 0.5f, 20);
    };
    for (const float percent : { 0.0f, 100.0f })
    {
        CHECK (difference (run ({ "inputXfrmOut", "xfrmOut", "gainTubeOut" }, "tubeDrive", percent), run ({ "inputXfrmOut", "xfrmOut", "gainTubeOut" }, "tubeDrive", 50.0f)) <= 0.0f);
        CHECK (difference (run ({ "ampTubeOut", "outputTubeOut", "gainTubeOut" }, "xfrmDrive", percent), run ({ "ampTubeOut", "outputTubeOut", "gainTubeOut" }, "xfrmDrive", 50.0f)) < 1.0e-6f);
    }
}

TEST_CASE ("Drive changes the colour of quiet material, not its level", "[stage-drive]")
{
    for (const auto& stage : stages)
    {
        const auto level = [&] (float percent) { return juce::Decibels::gainToDecibels (harmonic (render ([&] (auto& p) { only (p, { stage.stageOut }); set (p, stage.knob, percent); }, 1000.0, 0.01f, 120), 1000.0, 1)); };
        const auto middle = level (50.0f);
        CAPTURE (stage.stageOut, middle, level (0.0f), level (100.0f));
        CHECK (level (0.0f) == Catch::Approx (middle).margin (0.1));
        CHECK (level (100.0f) == Catch::Approx (middle).margin (0.1));
    }
}

TEST_CASE ("Both drives at the top stay finite and bounded on hot material", "[stage-drive][finite]")
{
    for (const double hz : { 30.0, 1000.0 })
    {
        const auto out = render ([] (auto& p)
        {
            for (const auto* id : { "tubeDrive", "xfrmDrive", "tubeAmount", "xfrmAmount" }) set (p, id, 100.0f);
            set (p, "headroom", 6.0f);
            set (p, "makeup", 24.0f);
        }, hz, 1.0f, 60);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < out.getNumSamples(); ++i)
                // Exponent bits: Release builds assume there are no NaNs.
                if ((std::bit_cast<std::uint32_t> (out.getSample (ch, i)) & 0x7f800000U) == 0x7f800000U || std::abs (out.getSample (ch, i)) > 4.0f)
                {
                    CAPTURE (hz, ch, i, out.getSample (ch, i));
                    FAIL ("Out of bounds");
                }
        CHECK (out.getMagnitude (0, out.getNumSamples()) > 0.01f);
    }
}

TEST_CASE ("Sweeping a drive ramps without a click", "[stage-drive][smoothing]")
{
    constexpr int up = 40, down = 60, blocks = 90;
    for (const auto* knob : { "tubeDrive", "xfrmDrive" })
        for (const double hz : { 50.0, 400.0 })
        {
            CAPTURE (knob, hz);
            const auto at = [&] (float percent) { return render ([&] (auto& p) { setFullDrive (p); set (p, "threshold", 0.0f); set (p, knob, percent); }, hz, 0.25f, blocks); };
            const auto moved = render ([] (auto& p) { setFullDrive (p); set (p, "threshold", 0.0f); }, hz, 0.25f, blocks, [knob] (auto& p, int block)
            {
                if (block == up) set (p, knob, 100.0f);
                if (block == down) set (p, knob, 0.0f);
            });
            const auto whole = blocks * blockSize;
            const auto smooth = std::max ({ sharpestBend (at (0.0f), 8192, whole), sharpestBend (at (50.0f), 8192, whole), sharpestBend (at (100.0f), 8192, whole) });
            CAPTURE (smooth);
            CHECK (sharpestBend (moved, 8192, whole) < 1.2f * smooth + 1.0e-5f);
        }
}

TEST_CASE ("Dropping Xfrm Drive at once on bass lets go of no thump", "[stage-drive][smoothing]")
{
    // The iron's stored flux scales with the drive: over 20 ms this drop peaked at four
    // times the signal, so the drive takes 200 ms.
    const auto moved = render ([] (auto& p) { setFullDrive (p); set (p, "threshold", 0.0f); set (p, "xfrmDrive", 100.0f); }, 50.0, 0.25f, 90, [] (auto& p, int block)
    {
        if (block == 40) set (p, "xfrmDrive", 0.0f);
    });
    CHECK (moved.getMagnitude (0, 40 * blockSize, 50 * blockSize) < 1.1f * moved.getMagnitude (0, 20 * blockSize, 20 * blockSize));
}

TEST_CASE ("Dropping Xfrm Drive never starves the output tube", "[stage-drive][smoothing]")
{
    // The tube's stored charge must follow the iron's drive. Kept as it was, loud bass
    // dipped to a quarter for 0.1 s, or cut out for over a second with a capacitor grid.
    for (const float grid : { 0.0f, 2.0f })
        for (const float tube : { 50.0f, 100.0f })
        {
            CAPTURE (grid, tube);
            const Setup setup = [=] (auto& p)
            {
                only (p, { "outputTubeOut", "xfrmOut" });
                set (p, "tubeDrive", tube);
                auto voicing = p.getTubeVoicing().readAudio().voicing;
                voicing[TubeVoicing::outputGrid] = grid;
                p.getTubeVoicing().setCurrent (voicing);
            };
            const auto moved = render ([&] (auto& p) { setup (p); set (p, "xfrmDrive", 100.0f); }, 50.0, 1.0f, 130, [] (auto& p, int block)
            {
                if (block == 90) set (p, "xfrmDrive", 0.0f);
            });
            const auto settled = render ([&] (auto& p) { setup (p); set (p, "xfrmDrive", 0.0f); }, 50.0, 1.0f, 130);
            const auto level = settled.getMagnitude (0, 120 * blockSize, 4 * blockSize);
            for (int block = 109; block < 128; block += 2)
            {
                const auto now = moved.getMagnitude (0, block * blockSize, 2 * blockSize);
                CAPTURE (block, now, level);
                CHECK (now > 0.85f * level);
                CHECK (now < 1.15f * level);
            }
        }
}

TEST_CASE ("Xfrm Drive does nothing to the output tube with the irons out", "[stage-drive][smoothing]")
{
    const Setup setup = [] (auto& p) { only (p, { "outputTubeOut" }); };
    const auto still = render (setup, 200.0, 1.0f, 80);
    const auto moved = render (setup, 200.0, 1.0f, 80, [] (auto& p, int block)
    {
        if (block == 30) set (p, "xfrmDrive", 100.0f);
        if (block == 55) set (p, "xfrmDrive", 0.0f);
    });
    CHECK (difference (moved, still) < 2.0e-3f);
}

TEST_CASE ("Sessions before the drives load at 50 %", "[stage-drive][state]")
{
    PluginProcessor processor;
    // What the panel saved while these knobs did nothing, then briefly as mixes.
    processor.setPanelSetting ("tubeMix", 0.25);
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    auto tree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize())));
    for (const auto* id : { "tubeDrive", "xfrmDrive" })
    {
        tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
        tree.appendChild ({ "PARAM", { { "id", juce::String (id).replace ("Drive", "Mix") }, { "value", 100.0f } } }, nullptr);
    }
    tree.removeProperty (BaParameters::defaultsVersionId, nullptr); // It was not there then.
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);
    PluginProcessor older;
    for (const auto* id : { "tubeDrive", "xfrmDrive" }) set (older, id, 80.0f);
    older.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    for (const auto* id : { "tubeDrive", "xfrmDrive" }) CHECK (parameter (older, id)->getValue() == Catch::Approx (0.5f));
}

TEST_CASE ("Sessions from before the new Threshold, Headroom and drive defaults keep their sound", "[stage-drive][overdrive][state]")
{
    struct Drive { const char* id; float before, now; };
    constexpr std::array drives { Drive { "threshold", -18.0f, 0.0f }, Drive { "threshold2", -18.0f, 0.0f }, Drive { "headroom", 14.0f, 18.0f }, Drive { "tubeDrive", 50.0f, 0.0f }, Drive { "xfrmDrive", 50.0f, 0.0f } };
    enum class Saved { missing, withoutValue, withValue };
    const auto stateOf = [&] (Saved saved, bool older)
    {
        PluginProcessor source;
        juce::MemoryBlock block;
        source.getStateInformation (block);
        auto tree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize())));
        for (const auto& drive : drives)
        {
            auto child = tree.getChildWithProperty ("id", drive.id);
            REQUIRE (child.hasProperty ("value"));
            if (saved == Saved::missing) tree.removeChild (child, nullptr);
            if (saved == Saved::withoutValue) child.removeProperty ("value", nullptr);
            if (saved == Saved::withValue) child.setProperty ("value", juce::String (drive.id).startsWith ("threshold") ? -20.0f : 20.0f, nullptr);
        }
        if (older) tree.removeProperty (BaParameters::defaultsVersionId, nullptr);
        juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);
        return block;
    };
    const auto load = [] (PluginProcessor& p, const juce::MemoryBlock& block) { p.setStateInformation (block.getData(), static_cast<int> (block.getSize())); };
    const auto value = [] (PluginProcessor& p, const char* id) { auto* x = parameter (p, id); return x->convertFrom0to1 (x->getValue()); };

    for (const auto& drive : drives)
    {
        CAPTURE (drive.id);
        PluginProcessor fresh;
        CHECK (value (fresh, drive.id) == Catch::Approx (drive.now).margin (0.01));
        for (const auto saved : { Saved::missing, Saved::withoutValue })
            for (const bool moved : { false, true }) // Whatever the instance was set to.
            {
                PluginProcessor p;
                if (moved) set (p, drive.id, juce::String (drive.id).startsWith ("threshold") ? -25.0f : 25.0f);
                load (p, stateOf (saved, true));
                CHECK (value (p, drive.id) == Catch::Approx (drive.before).margin (0.01));
                // Saved again by this version, it stays there.
                juce::MemoryBlock again;
                p.getStateInformation (again);
                PluginProcessor reopened;
                load (reopened, again);
                CHECK (value (reopened, drive.id) == Catch::Approx (drive.before).margin (0.01));
                // A session of this version after it is not taken for an older one.
                load (p, stateOf (saved, false));
                CHECK (value (p, drive.id) == Catch::Approx (drive.now).margin (0.01));
            }
        for (const bool older : { false, true })
        {
            PluginProcessor p;
            load (p, stateOf (Saved::withValue, older));
            CHECK (value (p, drive.id) == Catch::Approx (juce::String (drive.id).startsWith ("threshold") ? -20.0f : 20.0f).margin (0.01));
        }
    }
}
