#include "helpers/FullDrive.h"
#include <FrontPanel.h>
#include <PluginProcessor.h>
#include <dsp/Saturation.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <complex>

// The saturation lights (docs/SaturationLight.md): each channel's reading against the
// distortion its audio really has.
namespace
{
struct Tone
{
    double real = 0;                 // Harmonics 2-9 of the left output, in percent.
    std::array<float, 2> reading {}; // What the lights are given, over the same time.
};
void set (PluginProcessor& processor, const juce::String& id, float value)
{
    auto& p = processor.getRangedParameter (id);
    p.setValueNotifyingHost (p.convertTo0to1 (value));
}
void drive (PluginProcessor& processor, float headroom, float tube, float xfrm)
{
    set (processor, BaParameters::headroom.id, headroom);
    set (processor, "tubeDrive", tube);
    set (processor, "xfrmDrive", xfrm);
}
// A tone into both channels, or one; measured once the stages have settled.
Tone play (PluginProcessor& processor, double hz, double levelDb, int channels = 2, bool right = true, int blockSize = 480)
{
    processor.prepareToPlay (48000.0, blockSize);
    juce::AudioBuffer<float> audio (channels, blockSize);
    juce::MidiBuffer midi;
    std::array<std::complex<double>, 10> harmonics {};
    Tone tone;
    const auto gain = std::pow (10.0, levelDb / 20.0), step = 2.0 * juce::MathConstants<double>::pi * hz / 48000.0;
    // Whole cycles: every tone here fits 100 ms.
    for (int n = 0; n < 48000; n += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
            for (int ch = 0; ch < channels; ++ch)
                audio.setSample (ch, i, ch == 1 && ! right ? 0.0f : static_cast<float> (gain * std::sin (step * (n + i))));
        processor.processBlock (audio, midi);
        const auto reading = processor.readSaturation();
        if (n < 38400) continue;
        for (std::size_t ch = 0; ch < 2; ++ch) tone.reading[ch] = std::max (tone.reading[ch], reading[ch]);
        for (int i = 0; i < blockSize; ++i)
            for (std::size_t k = 1; k < harmonics.size(); ++k)
                harmonics[k] += static_cast<double> (audio.getSample (0, i)) * std::polar (1.0, -step * static_cast<double> (k) * (n + i));
    }
    auto power = 0.0;
    for (std::size_t k = 2; k < harmonics.size(); ++k) power += std::norm (harmonics[k]);
    tone.real = 100.0 * std::sqrt (power) / std::abs (harmonics[1]);
    return tone;
}
}

TEST_CASE ("The saturation light reads the distortion the audio has", "[saturation]")
{
    struct Setting { float headroom, tube, xfrm, threshold, air; double hz, levelDb; };
    for (const auto& s : {
             Setting { 18, 0, 0, 0, 0, 1000, -12 }, { 18, 0, 0, 0, 0, 1000, 0 },  // The defaults: clean.
             { 18, 50, 50, 0, 0, 1000, -6 }, { 18, 50, 50, 0, 0, 100, 0 },        // As calibrated.
             { 18, 100, 0, 0, 0, 1000, -12 }, { 18, 100, 0, 0, 0, 50, -18 },      // Tube Drive.
             { 18, 0, 100, 0, 0, 50, -12 }, { 18, 0, 100, 0, 0, 100, 0 },         // Xfrm Drive: the bass.
             { 18, 0, 100, 0, 0, 1000, 0 },                                       // And not the rest.
             { 18, 0, 0, -20, 0, 1000, 0 }, { 10, 50, 50, -18, 0, 1000, -6 },     // Gain tubes compressing.
             { 18, 0, 0, 0, 100, 5000, -6 } })                                    // AIR.
    {
        CAPTURE (s.headroom, s.tube, s.xfrm, s.threshold, s.air, s.hz, s.levelDb);
        PluginProcessor processor;
        drive (processor, s.headroom, s.tube, s.xfrm);
        set (processor, CompressorParameters::threshold.id, s.threshold);
        set (processor, BaParameters::air.id, s.air);
        const auto tone = play (processor, s.hz, s.levelDb);
        CAPTURE (tone.real, tone.reading[0]);
        // Within half a colour of what the real distortion would show.
        CHECK (Saturation::heatFor (tone.reading[0]) == Catch::Approx (Saturation::heatFor (static_cast<float> (tone.real))).margin (0.5));
        CHECK (tone.reading[1] == Catch::Approx (tone.reading[0]).epsilon (0.25)); // A matched pair, not identical.
    }
}

TEST_CASE ("Both drives raise the saturation light", "[saturation]")
{
    const auto heat = [] (float tube, float xfrm, double hz)
    {
        PluginProcessor processor;
        drive (processor, 18, tube, xfrm);
        return Saturation::heatFor (play (processor, hz, -6).reading[0]);
    };
    CHECK (heat (0, 0, 1000) < 0.1f);
    CHECK (heat (0, 0, 50) < 0.1f); // Clean bass does not light it.
    CHECK (heat (50, 0, 1000) > 1.0f);
    CHECK (heat (100, 0, 1000) > 2.9f);
    CHECK (heat (0, 50, 1000) < 0.1f); // Iron saturates on bass.
    CHECK (heat (0, 100, 50) > 2.9f);
}

TEST_CASE ("The saturation light counts only stages that are heard", "[saturation]")
{
    PluginProcessor processor;
    drive (processor, 18, 100, 100);
    const auto read = [&processor] (double hz) { return play (processor, hz, -12).reading[0]; };
    const auto everything = read (1000);
    REQUIRE (everything > 2.0f);
    set (processor, BaParameters::mix.id, 50.0f);
    CHECK (read (1000) == Catch::Approx (0.5f * everything).epsilon (0.02));
    set (processor, BaParameters::mix.id, 100.0f);

    // Each part switched out takes its own share with it.
    set (processor, "ampTubeOut", 1.0f);
    CHECK (read (1000) < 0.3f);
    set (processor, "ampTubeOut", 0.0f);
    set (processor, "outputTubeOut", 1.0f);
    CHECK (read (1000) == Catch::Approx (everything).epsilon (0.05)); // The 5751 stays.
    set (processor, "ampTubeOut", 1.0f);
    CHECK (read (50) > 0.3f); // The irons alone.
    set (processor, "inputXfrmOut", 1.0f);
    set (processor, "xfrmOut", 1.0f);
    CHECK (read (50) < 0.1f);

    set (processor, "ampTubeOut", 0.0f);
    set (processor, BaParameters::bypass.id, 1.0f);
    CHECK (read (1000) <= 0.0f);
}

TEST_CASE ("Under a mix, the saturation light reads what is left of the distortion", "[saturation]")
{
    // The blended paths are rarely equally loud: the knob alone would not tell.
    const auto check = [] (PluginProcessor& processor, double levelDb)
    {
        const auto tone = play (processor, 1000, levelDb);
        CAPTURE (tone.real, tone.reading[0]);
        CHECK (Saturation::heatFor (tone.reading[0]) == Catch::Approx (Saturation::heatFor (static_cast<float> (tone.real))).margin (0.5));
        return tone.reading[0];
    };
    for (const auto mix : { 25.0f, 50.0f, 75.0f })
    {
        CAPTURE (mix);
        {
            PluginProcessor processor; // Parallel compression, not made up.
            set (processor, CompressorParameters::threshold.id, -30.0f);
            set (processor, "compMix", mix);
            check (processor, 0);
        }
        for (const auto out : { -12.0f, 12.0f })
        {
            PluginProcessor processor; // The whole plugin blended with a louder and a quieter dry signal.
            drive (processor, 18, 100, 0);
            set (processor, BaParameters::outGain.id, out);
            set (processor, BaParameters::mix.id, mix);
            check (processor, -12);
        }
    }
    // The gain tubes fade out with Comp Mix altogether.
    PluginProcessor processor;
    set (processor, CompressorParameters::threshold.id, -20.0f);
    CHECK (check (processor, 0) > 1.0f);
    set (processor, "compMix", 0.0f);
    CHECK (check (processor, 0) < 0.3f);
}

TEST_CASE ("The saturation light counts the workbench's gain tube settings", "[saturation]")
{
    struct Setting { float tube, imbalance, threshold; double levelDb; };
    for (const auto& s : { Setting { 0, 20, 0, 0 }, { 0, 20, 0, -6 }, { 0, 20, -20, 0 }, { 1, 0, -20, 0 }, { 1, 20, 0, 0 } })
    {
        CAPTURE (s.tube, s.imbalance, s.threshold, s.levelDb);
        PluginProcessor processor;
        set (processor, CompressorParameters::threshold.id, s.threshold);
        processor.getGainTubeVoicing().setCurrent ({ s.tube, 0.0f, s.imbalance });
        const auto tone = play (processor, 1000, s.levelDb);
        CAPTURE (tone.real, tone.reading[0]);
        CHECK (Saturation::heatFor (tone.reading[0]) == Catch::Approx (Saturation::heatFor (static_cast<float> (tone.real))).margin (0.5));
    }
}

TEST_CASE ("Each channel lights its own saturation light", "[saturation]")
{
    PluginProcessor processor;
    drive (processor, 18, 100, 0);
    set (processor, CompressorParameters::channelModeId, 0.0f);
    const auto left = play (processor, 1000, -12, 2, false).reading;
    CHECK (left[0] > 1.0f);
    CHECK (left[1] < 0.05f);
    // In M/S the lights are Mid's and Side's: a centred signal has no Side.
    set (processor, CompressorParameters::channelModeId, 3.0f);
    const auto mid = play (processor, 1000, -12).reading;
    CHECK (mid[0] > 1.0f);
    CHECK (mid[1] < 0.05f);
}

TEST_CASE ("The saturation reading does not depend on the block size", "[saturation]")
{
    const auto read = [] (int blockSize)
    {
        PluginProcessor processor;
        drive (processor, 18, 50, 100);
        return play (processor, 50, -12, 2, true, blockSize).reading[0];
    };
    const auto usual = read (480);
    CHECK (read (32) == Catch::Approx (usual).epsilon (0.1));
    CHECK (read (4800) == Catch::Approx (usual).epsilon (0.1));
}

TEST_CASE ("The saturation light goes out in silence", "[saturation]")
{
    PluginProcessor processor;
    drive (processor, 10, 100, 100);
    play (processor, 30, 0);
    juce::AudioBuffer<float> audio (2, 480);
    juce::MidiBuffer midi;
    auto last = 0.0f;
    for (int block = 0; block < 100; ++block)
    {
        audio.clear();
        processor.processBlock (audio, midi);
        const auto reading = processor.readSaturation()[0];
        if (block > 50) last = std::max (last, reading);
    }
    CHECK (last < 0.1f);
}

TEST_CASE ("The panel's saturation light follows the drives", "[saturation][ui]")
{
    PluginProcessor processor;
    const auto lit = [&processor] (float tube)
    {
        drive (processor, 18, tube, 0);
        play (processor, 1000, -12);
        // What the last blocks left for the panel.
        juce::AudioBuffer<float> audio (2, 480);
        juce::MidiBuffer midi;
        for (int i = 0; i < 480; ++i)
            for (int ch = 0; ch < 2; ++ch)
                audio.setSample (ch, i, 0.25f * static_cast<float> (std::sin (0.1309 * i)));
        FrontPanel panel (processor);
        processor.processBlock (audio, midi);
        panel.updateDisplays();
        return panel.saturationLed (0).getHeat();
    };
    CHECK (lit (0.0f) < 0.1f);
    CHECK (lit (50.0f) > 0.5f);
    CHECK (lit (100.0f) > 2.0f);
}

TEST_CASE ("The saturation light's colours are easy to tell apart", "[saturation]")
{
    PluginProcessor processor;
    FrontPanel panel (processor);
    for (int channel = 0; channel < 2; ++channel)
    {
        CAPTURE (channel);
        auto& led = panel.saturationLed (channel);
        const auto colour = [&led] (float heat)
        {
            led.setHeat (heat);
            const auto picture = led.createComponentSnapshot (led.getLocalBounds(), true, 1.0f);
            return picture.getPixelAt (picture.getWidth() / 2, picture.getHeight() / 2);
        };
        const auto green = colour (1), orange = colour (2), red = colour (3);
        const auto degrees = [] (juce::Colour c) { return c.getHue() * 360.0f; };
        CHECK (std::abs (degrees (green) - 110) < 25);
        CHECK (std::abs (degrees (orange) - 25) < 8);
        CHECK (std::abs (degrees (red) - 7) < 6);
        // Not washed out to mint, peach and pink, as they first were (0.26, 0.35 and 0.4).
        CHECK (green.getSaturation() > 0.4f);
        CHECK (orange.getSaturation() > 0.55f);
        CHECK (red.getSaturation() > 0.6f);
    }
}
