#include "helpers/FullDrive.h"
#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <thread>

// The oversampling menu (owner decision 2026-11-10, docs/Oversampling.md): AUTO is
// the engine's own amount, x1 is none, and a manual choice covers the whole chain.
namespace
{
constexpr std::array rates { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
constexpr int blockSize = 512;
constexpr double twoPi = juce::MathConstants<double>::twoPi;

juce::RangedAudioParameter& parameter (PluginProcessor& processor, const char* id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID == id)
            return *ranged;
    FAIL ("No parameter " << id);
    throw std::logic_error (id);
}
void set (PluginProcessor& processor, const char* id, float value)
{
    auto& p = parameter (processor, id);
    p.setValueNotifyingHost (p.convertTo0to1 (value));
}
// Working compression through every stage.
void working (PluginProcessor& p)
{
    setFullDrive (p);
    set (p, "threshold", -24.0f);
    set (p, "air", 50.0f);
}
juce::AudioBuffer<float> sine (double rate, double hz, float level, int samples, int start = 0)
{
    juce::AudioBuffer<float> x (2, samples);
    for (int n = 0; n < samples; ++n)
        for (int ch = 0; ch < 2; ++ch)
            x.setSample (ch, n, level * static_cast<float> (std::sin (twoPi * hz * (start + n) / rate)));
    return x;
}
// Runs the audio through in place, calling `before` at each block.
void run (PluginProcessor& processor, juce::AudioBuffer<float>& audio, int size = blockSize, const std::function<void (int)>& before = {})
{
    juce::MidiBuffer midi;
    for (int start = 0, block = 0; start < audio.getNumSamples(); start += size, ++block)
    {
        if (before) before (block);
        juce::AudioBuffer<float> part (audio.getArrayOfWritePointers(), 2, start, std::min (size, audio.getNumSamples() - start));
        processor.processBlock (part, midi);
    }
}
double rms (const juce::AudioBuffer<float>& x, int start, int count) { return static_cast<double> (x.getRMSLevel (0, start, count)); }
double db (double ratio) { return 20.0 * std::log10 (std::max (ratio, 1.0e-12)); }

// Magnitude of the filters' round trip alone at `hz`.
double roundTripGain (double rate, int factor, double hz)
{
    constexpr int length = 8192;
    juce::dsp::Oversampling<double> filters (1);
    MagneticAudio::prepareLiveFilters (filters, factor, rate);
    juce::AudioBuffer<double> buffer (1, MagneticAudio::capacity);
    std::complex<double> sum;
    for (int start = 0; start < length; start += MagneticAudio::capacity)
    {
        buffer.clear();
        if (start == 0) buffer.setSample (0, 0, 1.0);
        juce::dsp::AudioBlock<double> base (buffer);
        filters.processSamplesUp (base);
        filters.processSamplesDown (base);
        for (int n = 0; n < MagneticAudio::capacity; ++n)
            sum += buffer.getSample (0, n) * std::polar (1.0, -twoPi * hz * (start + n) / rate);
    }
    return std::abs (sum);
}

struct Spectrum { double fundamental = 0, harmonics = 0, others = 0; }; // Amplitude, relative dB, relative dB.
Spectrum analyse (const juce::AudioBuffer<float>& audio, int start, int order, int bin, double rate)
{
    const auto size = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> data (static_cast<std::size_t> (size) * 2);
    std::copy_n (audio.getReadPointer (0, start), size, data.begin());
    fft.performFrequencyOnlyForwardTransform (data.data(), true);
    double harmonics = 0, others = 0;
    const auto fundamental = static_cast<double> (data[static_cast<std::size_t> (bin)]);
    for (int k = 2; k < size / 2 && k * rate / size <= 20000.0; ++k)
    {
        if (k == bin) continue;
        const auto power = std::pow (static_cast<double> (data[static_cast<std::size_t> (k)]), 2.0);
        (k % bin == 0 ? harmonics : others) += power;
    }
    return { fundamental * 2.0 / size, db (std::sqrt (harmonics) / fundamental), db (std::sqrt (others) / fundamental) };
}
}

TEST_CASE ("Export the oversampling table", "[.oversampling-report]")
{
    std::cout << "rate choice factor latency | level dB, harmonics dB, aliasing dB at 5 kHz | GR | cpu % default, cpu % everything | build ms\n";
    for (const auto rate : rates)
        for (int choice = 0; choice < OversamplingChoice::count; ++choice)
        {
            constexpr int order = 14;
            const auto bin = static_cast<int> (2 * std::round ((5000.0 * (1 << order) / rate - 1) / 2) + 1);
            PluginProcessor processor;
            working (processor);
            set (processor, "tubeDrive", 100.0f);
            processor.setOversampling (choice);
            const auto t = std::chrono::steady_clock::now();
            processor.prepareToPlay (rate, blockSize);
            const auto buildMs = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t).count();
            const auto settle = static_cast<int> (rate);
            auto audio = sine (rate, bin * rate / (1 << order), 0.5f, settle + (1 << order));
            run (processor, audio);
            const auto s = analyse (audio, settle, order, bin, rate);
            const auto cpu = [rate, choice] (bool everything)
            {
                PluginProcessor p;
                if (everything) working (p);
                p.setOversampling (choice);
                p.prepareToPlay (rate, blockSize);
                std::vector<double> times;
                juce::MidiBuffer midi;
                for (int b = 0; b < 160; ++b)
                {
                    auto part = sine (rate, 220.0, 0.5f, blockSize, b * blockSize);
                    const auto from = std::chrono::steady_clock::now();
                    p.processBlock (part, midi);
                    if (b >= 40) times.push_back (std::chrono::duration<double> (std::chrono::steady_clock::now() - from).count());
                }
                std::sort (times.begin(), times.end());
                return 100.0 * times[times.size() / 2] * rate / blockSize;
            };
            std::cout << std::fixed << std::setprecision (2) << rate << ' ' << OversamplingChoice::names[static_cast<std::size_t> (choice)] << ' ' << OversamplingChoice::factorFor (choice, rate) << ' '
                      << processor.getLatencySamples() << " | " << db (s.fundamental / 0.5) << ", " << s.harmonics << ", " << s.others << " | " << processor.getGainReductionDb()
                      << " | " << cpu (false) << ", " << cpu (true) << " | " << buildMs << std::endl;
        }
}

TEST_CASE ("AUTO follows the sample rate and manual choices are exact", "[oversampling]")
{
    using namespace OversamplingChoice;
    for (const auto& [rate, expected] : { std::pair { 44100.0, 4 }, { 48000.0, 4 }, { 88200.0, 2 }, { 96000.0, 2 }, { 176400.0, 1 }, { 192000.0, 1 } })
    {
        CHECK (factorFor (automatic, rate) == expected);
        for (const auto& [choice, factor] : { std::pair { 1, 1 }, { 2, 2 }, { 3, 4 }, { 4, 8 }, { 5, 16 } })
            CHECK (factorFor (choice, rate) == factor);
    }
    CHECK (bounded (-1) == automatic);
    CHECK (bounded (count) == automatic);
}

TEST_CASE ("Every oversampling filter is flat to 20 kHz with a whole-sample delay", "[oversampling]")
{
    // Latency at x2, x4, x8 and x16; AUTO's own (78 / 48 / 11 / 0) are as before the menu.
    const std::array<std::array<int, 4>, 6> latencies { { { 69, 78, 81, 82 }, { 39, 48, 51, 52 }, { 11, 20, 23, 24 }, { 11, 20, 23, 24 }, { 11, 20, 23, 24 }, { 11, 20, 23, 24 } } };
    for (std::size_t r = 0; r < rates.size(); ++r)
        for (std::size_t i = 0; i < 4; ++i)
        {
            const auto factor = 2 << i;
            CAPTURE (rates[r], factor);
            juce::dsp::Oversampling<double> filters (1);
            MagneticAudio::prepareLiveFilters (filters, factor, rates[r]);
            CHECK (filters.getLatencyInSamples() == Catch::Approx (latencies[r][i]).margin (1.0e-9));
            CHECK (latencies[r][i] <= MagneticAudio::maximumLatency);
            for (const auto hz : { 100.0, 5000.0, 15000.0, 20000.0 })
                CHECK (std::abs (db (roundTripGain (rates[r], factor, hz))) < 0.01);

            // Up alone: a 15 kHz tone leaves no image around any multiple of the rate.
            juce::dsp::Oversampling<double> up (1);
            MagneticAudio::prepareLiveFilters (up, factor, rates[r]);
            juce::AudioBuffer<double> buffer (1, MagneticAudio::capacity);
            const auto bin = rates[r] / MagneticAudio::capacity, hz = bin * std::round (15000.0 / bin); // Whole periods per block.
            for (int block = 0; block < 4; ++block)
            {
                for (int n = 0; n < MagneticAudio::capacity; ++n)
                    buffer.setSample (0, n, std::sin (twoPi * hz * (block * MagneticAudio::capacity + n) / rates[r]));
                juce::dsp::AudioBlock<double> base (buffer);
                auto high = up.processSamplesUp (base);
                if (block < 3) continue;
                const auto level = [&] (double frequency)
                {
                    std::complex<double> sum;
                    for (std::size_t n = 0; n < high.getNumSamples(); ++n)
                        sum += high.getSample (0, static_cast<int> (n)) * std::polar (1.0, -twoPi * frequency * static_cast<double> (n) / (rates[r] * factor));
                    return std::abs (sum) / static_cast<double> (high.getNumSamples());
                };
                const auto wanted = level (hz);
                for (int k = 1; k <= factor / 2; ++k)
                    for (const auto image : { k * rates[r] - hz, k * rates[r] + hz })
                        if (image < 0.5 * factor * rates[r])
                        {
                            CAPTURE (hz, image);
                            CHECK (db (level (image) / wanted) < -90.0);
                        }
            }
        }
}

TEST_CASE ("Unusual sample rates take every oversampling choice", "[oversampling]")
{
    for (const auto rate : { 32000.0, 64000.0 })
        for (int choice = 1; choice < OversamplingChoice::count; ++choice)
        {
            CAPTURE (rate, choice);
            PluginProcessor processor;
            processor.setOversampling (choice);
            processor.prepareToPlay (rate, blockSize);
            CHECK (processor.getLatencySamples() <= MagneticAudio::maximumLatency);
            auto audio = sine (rate, 500.0, 0.3f, 4096);
            run (processor, audio);
            CHECK (std::isfinite (rms (audio, 0, 4096)));
            CHECK (rms (audio, 2048, 2048) > 0.01);
        }
}

TEST_CASE ("AUTO is the default and the same sound as its own factor", "[oversampling]")
{
    juce::AudioBuffer<float> results[2];
    for (int i = 0; i < 2; ++i)
    {
        PluginProcessor processor;
        working (processor);
        CHECK (processor.getOversampling() == OversamplingChoice::automatic);
        if (i == 1) processor.setOversampling (3); // x4.
        processor.prepareToPlay (48000.0, blockSize);
        CHECK (processor.getLatencySamples() == 48);
        results[i] = sine (48000.0, 440.0, 0.5f, 8192);
        run (processor, results[i]);
    }
    for (int n = 0; n < results[0].getNumSamples(); ++n)
        if (! juce::exactlyEqual (results[0].getSample (0, n), results[1].getSample (0, n))) { FAIL ("Differs at " << n); }
    SUCCEED();
}

TEST_CASE ("Every oversampling choice keeps the compression and the level", "[oversampling]")
{
    // A mid tone, and a low one hard into the irons.
    for (const auto& [hz, drive] : { std::pair { 1000.0, 50.0f }, { 50.0, 90.0f } })
    {
        std::array<double, OversamplingChoice::count> level {}, reduction {};
        for (int choice = 0; choice < OversamplingChoice::count; ++choice)
        {
            PluginProcessor processor;
            working (processor);
            set (processor, "xfrmDrive", drive);
            processor.setOversampling (choice);
            processor.prepareToPlay (48000.0, blockSize);
            auto audio = sine (48000.0, hz, 0.7f, 24000);
            run (processor, audio);
            const auto i = static_cast<std::size_t> (choice);
            level[i] = db (rms (audio, 24000 - 9600, 9600));
            reduction[i] = static_cast<double> (processor.getGainReductionDb());
            CAPTURE (hz, choice);
            CHECK (reduction[i] > 3.0);
            CHECK (level[i] == Catch::Approx (level[0]).margin (0.05));
            CHECK (reduction[i] == Catch::Approx (reduction[0]).margin (0.05));
        }
    }
}

TEST_CASE ("Treble stays close to AUTO from x2 up", "[oversampling]")
{
    // x1 has no room above the audio: AIR's top and the detector's peaks move a
    // little there, by design (docs/Oversampling.md).
    for (const auto hz : { 6000.0, 12000.0 })
    {
        std::array<double, OversamplingChoice::count> level {};
        for (int choice = 0; choice < OversamplingChoice::count; ++choice)
        {
            PluginProcessor processor;
            working (processor);
            set (processor, "air", 100.0f);
            processor.setOversampling (choice);
            processor.prepareToPlay (48000.0, blockSize);
            auto audio = sine (48000.0, hz + 7.0, 0.5f, 24000);
            run (processor, audio);
            level[static_cast<std::size_t> (choice)] = db (rms (audio, 24000 - 9600, 9600));
            CAPTURE (hz, choice, level[0], processor.getGainReductionDb());
            CHECK (level[static_cast<std::size_t> (choice)] == Catch::Approx (level[0]).margin (choice == 1 ? 0.6 : 0.05));
        }
    }
}

TEST_CASE ("Changing the oversampling while playing is a short clean dip", "[oversampling][smoothing]")
{
    constexpr double rate = 48000.0, hz = 300.0;
    constexpr int change = 24576, length = 49152;
    // The analog detector, then the Digital one.
    for (const auto& [from, to, setup] : { std::tuple { 0, 1, 0 }, { 1, 5, 0 }, { 5, 2, 0 }, { 4, 0, 0 }, { 0, 2, 1 } })
    {
        CAPTURE (from, to, setup);
        PluginProcessor processor;
        working (processor);
        if (setup == 1)
        {
            DetectorVoicing::Values digital;
            digital[DetectorVoicing::detector] = 1.0f;
            processor.getDetectorVoicing().setCurrent (digital);
        }
        set (processor, "release", 1000.0f);
        processor.setOversampling (from);
        processor.prepareToPlay (rate, blockSize);
        auto audio = sine (rate, hz, 0.5f, length);
        auto before = 0.0f, lowest = 100.0f, highest = 0.0f;
        run (processor, audio, blockSize, [&] (int block)
        {
            if (block * blockSize > change)
            {
                lowest = std::min (lowest, processor.getGainReductionDb());
                highest = std::max (highest, processor.getGainReductionDb());
            }
            if (block * blockSize != change) return;
            before = processor.getGainReductionDb();
            processor.setOversampling (to);
        });
        juce::dsp::Oversampling<double> filters (1);
        const auto factor = OversamplingChoice::factorFor (to, rate);
        MagneticAudio::prepareLiveFilters (filters, factor, rate);
        const auto latency = juce::roundToInt (filters.getLatencyInSamples());
        CHECK (processor.getLatencySamples() == latency);
        // The compression goes on where it was: no burst, no pumping.
        CHECK (before > 5.0f);
        CHECK (lowest > before - 0.3f);
        CHECK (highest < before + 0.3f);
        // No step the tone itself does not make, and back within 40 ms.
        const auto peak = audio.getMagnitude (0, change - 9600, 9600);
        const auto dip = static_cast<int> (0.035 * rate) + latency + 2;
        for (int n = change - 9600; n < length; ++n)
            if (std::abs (audio.getSample (0, n) - audio.getSample (0, n - 1)) > 1.2f * peak * static_cast<float> (twoPi * hz / rate)) { FAIL ("A step at " << n - change); }
        CHECK (audio.getMagnitude (0, change + 300, 900) < 1.0e-6f);
        CHECK (rms (audio, change + dip, 4800) == Catch::Approx (rms (audio, change - 4800, 4800)).epsilon (0.03));
    }
}

TEST_CASE ("The workbench's level match goes on through an oversampling change", "[oversampling][smoothing]")
{
    // A tone driven far into the output tube, which clips and loses level.
    constexpr int change = 48128, length = 57600; // 94 blocks.
    std::array<double, 2> before {}, after {};
    for (const auto matched : { false, true })
    {
        PluginProcessor processor;
        set (processor, "threshold", 0.0f);
        for (const auto* id : { "compOff", "compOff2", "gainTubeOut", "ampTubeOut", "inputXfrmOut" }) set (processor, id, 1.0f);
        for (const auto* id : { "tubeAmount", "tubeDrive" }) set (processor, id, 100.0f);
        set (processor, "headroom", parameter (processor, "headroom").getNormalisableRange().start);
        set (processor, "inGain", 12.0f);
        processor.getTubeVoicing().setLevelMatch (matched);
        processor.prepareToPlay (48000.0, blockSize);
        auto audio = sine (48000.0, 200.0, 1.0f, length);
        run (processor, audio, blockSize, [&] (int block) { if (block * blockSize == change) processor.setOversampling (2); });
        const auto i = static_cast<std::size_t> (matched);
        before[i] = db (rms (audio, change - 4800, 4800));
        after[i] = db (rms (audio, change + 2400, 2400)); // From 50 ms.
    }
    CHECK (std::abs (before[1] - before[0]) > 2.0); // The match is doing something.
    CHECK (std::abs (after[1] - before[1]) < std::abs (after[0] - before[0]) + 0.2);
}

TEST_CASE ("A stage switched off along with an oversampling change comes back clean", "[oversampling]")
{
    for (const auto air : { true, false })
    {
        CAPTURE (air);
        PluginProcessor processor;
        set (processor, "threshold", 0.0f);
        for (const auto* id : { "compOff", "compOff2" }) set (processor, id, 1.0f);
        const auto stage = [&] (bool in)
        {
            if (air) set (processor, "air", in ? 100.0f : 0.0f);
            else for (const auto* id : { "outputTubeOut", "xfrmOut" }) set (processor, id, in ? 0.0f : 1.0f);
        };
        if (! air)
        {
            processor.getTubeVoicing().setLevelMatch (true);
            for (const auto* id : { "tubeAmount", "tubeDrive" }) set (processor, id, 100.0f);
            set (processor, "headroom", parameter (processor, "headroom").getNormalisableRange().start);
            set (processor, "inGain", 12.0f);
        }
        stage (true);
        processor.prepareToPlay (48000.0, blockSize);
        auto loud = sine (48000.0, air ? 12000.0 : 200.0, 1.0f, 24576);
        run (processor, loud);
        // As a session loaded while the host is stopped: both at once.
        processor.reset();
        stage (false);
        processor.setOversampling (2);
        const auto quiet = [&] (int samples) { auto x = sine (48000.0, air ? 12000.0 : 200.0, 0.003f, samples); run (processor, x); return x; };
        quiet (4096);
        stage (true);
        const auto back = quiet (48000);
        const auto settled = rms (back, 38400, 9600);
        CHECK (db (rms (back, 0, 480) / settled) == Catch::Approx (0.0).margin (0.5)); // The first 10 ms.
        CHECK (db (rms (back, 1920, 960) / settled) == Catch::Approx (0.0).margin (0.05));
    }
}

TEST_CASE ("An oversampling change does not depend on the block size", "[oversampling][smoothing]")
{
    constexpr int change = 8192, length = 16384;
    juce::AudioBuffer<float> reference;
    for (const auto size : { 512, 64, 4096 })
    {
        CAPTURE (size);
        PluginProcessor processor;
        working (processor);
        processor.setOversampling (1);
        processor.prepareToPlay (48000.0, size);
        auto audio = sine (48000.0, 300.0, 0.5f, length);
        run (processor, audio, size, [&] (int block) { if (block * size == change) processor.setOversampling (2); });
        if (size == 512) { reference = audio; continue; }
        auto worst = 0.0f;
        for (int n = 0; n < length; ++n) worst = std::max (worst, std::abs (audio.getSample (1, n) - reference.getSample (1, n)));
        CHECK (worst < 1.0e-4f);
    }
}

TEST_CASE ("Before any audio the oversampling changes without a dip", "[oversampling]")
{
    juce::AudioBuffer<float> results[2];
    for (int i = 0; i < 2; ++i)
    {
        PluginProcessor processor;
        working (processor);
        if (i == 0) processor.setOversampling (2);
        processor.prepareToPlay (48000.0, blockSize);
        if (i == 1) { processor.setOversampling (5); processor.setOversampling (2); }
        results[i] = sine (48000.0, 440.0, 0.5f, 4096);
        run (processor, results[i]);
        CHECK (processor.getLatencySamples() == 39);
    }
    for (int n = 0; n < results[0].getNumSamples(); ++n)
        if (! juce::exactlyEqual (results[0].getSample (0, n), results[1].getSample (0, n))) { FAIL ("Differs at " << n); }
}

TEST_CASE ("A change while the host is stopped does not eat the first beat", "[oversampling]")
{
    PluginProcessor processor;
    processor.prepareToPlay (48000.0, blockSize);
    auto audio = sine (48000.0, 1000.0, 0.3f, 8192);
    run (processor, audio);
    processor.reset();
    processor.setOversampling (2);
    audio = sine (48000.0, 1000.0, 0.3f, 4096);
    run (processor, audio);
    CHECK (rms (audio, 48, 960) > 0.05);
    // Stopped in the middle of a change: that is over too.
    processor.setOversampling (1);
    audio = sine (48000.0, 1000.0, 0.3f, 512);
    run (processor, audio);
    processor.reset();
    audio = sine (48000.0, 1000.0, 0.3f, 4096);
    run (processor, audio);
    CHECK (rms (audio, 48, 960) > 0.05);
}

TEST_CASE ("Bypass and dry stay an exact delay at every oversampling choice", "[oversampling]")
{
    PluginProcessor processor;
    set (processor, "bypass", 1.0f);
    processor.prepareToPlay (48000.0, blockSize);
    for (int choice = 0; choice < OversamplingChoice::count; ++choice)
    {
        CAPTURE (choice);
        processor.setOversampling (choice);
        juce::AudioBuffer<float> in (2, 8192);
        juce::Random random (7);
        for (int ch = 0; ch < 2; ++ch) for (int n = 0; n < 8192; ++n) in.setSample (ch, n, random.nextFloat() - 0.5f);
        auto out = in;
        run (processor, out);
        const auto latency = processor.getLatencySamples();
        auto exact = true;
        for (int n = 4096; n < 8192; ++n) exact &= juce::exactlyEqual (out.getSample (0, n), in.getSample (0, n - latency));
        CHECK (exact);
    }
}

TEST_CASE ("The oversampling choice is saved with the session", "[oversampling][state]")
{
    juce::MemoryBlock saved, old;
    {
        PluginProcessor processor;
        processor.getStateInformation (old); // Never chosen, as in sessions before the menu.
        processor.setOversampling (4);
        processor.getStateInformation (saved);
    }
    PluginProcessor processor;
    processor.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    CHECK (processor.getOversampling() == 4);
    processor.prepareToPlay (48000.0, blockSize);
    CHECK (processor.getLatencySamples() == 51);
    // A session loaded into a plugin that is already prepared takes effect too.
    processor.setStateInformation (old.getData(), static_cast<int> (old.getSize()));
    CHECK (processor.getOversampling() == OversamplingChoice::automatic);
    CHECK (processor.getLatencySamples() == 48);
    processor.setPanelSetting ("oversampling", 99);
    CHECK (processor.getOversampling() == OversamplingChoice::automatic);
}

TEST_CASE ("A host may prepare the plugin again as the latency changes", "[oversampling]")
{
    struct Host : juce::AudioProcessorListener
    {
        explicit Host (PluginProcessor& p) : processor (p) { processor.addListener (this); }
        ~Host() override { processor.removeListener (this); }
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
        {
            if (! details.latencyChanged) return;
            ++changes;
            processor.prepareToPlay (48000.0, blockSize);
        }
        PluginProcessor& processor;
        int changes = 0;
    };
    PluginProcessor processor;
    processor.prepareToPlay (48000.0, blockSize);
    Host host (processor);
    processor.setOversampling (1);
    CHECK (host.changes == 1);
    CHECK (processor.getLatencySamples() == 0);
    // Prepared at the new choice, so there is nothing left to switch: no dip.
    auto audio = sine (48000.0, 1000.0, 0.3f, 4096);
    run (processor, audio);
    CHECK (rms (audio, 48, 960) > 0.05);
}

TEST_CASE ("Oversampling changes from another thread always reach the audio thread", "[oversampling][threading]")
{
    const CompressorParameters::Values compressor;
    const BaParameters::Values values;
    SwitchableSignalPath path;
    path.prepare (48000.0, 32, compressor, values);
    std::atomic<bool> stop { false }, finite { true };
    std::thread audio ([&]
    {
        for (int block = 0; ! stop; ++block)
        {
            auto part = sine (48000.0, 440.0, 0.3f, 32, block * 32);
            path.process (part, 2, compressor, values);
            if (block % 5 == 0) path.interrupted(); // Swaps at once, so there are many.
            if (! std::isfinite (part.getMagnitude (0, 32)) || part.getMagnitude (0, 32) > 2.0f) finite = false;
        }
    });
    juce::Random random (11);
    for (int i = 0; i < 3000; ++i)
    {
        path.setOversampling (random.nextInt (4), compressor, values); // Up to x4: Debug is slow.
        if (i % 7 == 0) std::this_thread::sleep_for (std::chrono::microseconds (random.nextInt (500)));
    }
    path.setOversampling (2, compressor, values);
    stop = true;
    audio.join();
    CHECK (finite);
    auto last = sine (48000.0, 440.0, 0.3f, 9600);
    path.process (last, 2, compressor, values);
    CHECK (path.getOversamplingFactor() == 2);
    CHECK (rms (last, 4800, 4800) > 0.05);
}
