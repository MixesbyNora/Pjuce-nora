#include "SwitchableSignalPath.h"

SwitchableSignalPath::~SwitchableSignalPath()
{
    delete pending.exchange (nullptr);
    freeRetired();
}

int SwitchableSignalPath::prepare (double sampleRate, int maximumBlockSize,
    const CompressorParameters::Values& compressorValues, const BaParameters::Values& values)
{
    const juce::ScopedLock lock (changes);
    // A change still waiting is covered by preparing at the present choice.
    delete pending.exchange (nullptr);
    freeRetired();
    rate = audioRate = sampleRate;
    blockSize = maximumBlockSize;
    active->path.prepare (rate, blockSize, compressorValues, values, choice);
    factor = active->path.getOversamplingFactor();
    enter (Stage::running, 0);
    heard = false;
    stopped = false;
    channelPeaks = {};
    return active->path.getLatencySamples();
}

std::optional<int> SwitchableSignalPath::setOversampling (int newChoice,
    const CompressorParameters::Values& compressorValues, const BaParameters::Values& values)
{
    const juce::ScopedLock lock (changes);
    choice = OversamplingChoice::bounded (newChoice);
    if (! (rate > 0.0) || OversamplingChoice::factorFor (choice, rate) == factor)
        return std::nullopt;
    auto next = std::make_unique<Holder>();
    next->path.prepare (rate, blockSize, compressorValues, values, choice);
    factor = next->path.getOversamplingFactor();
    const auto latency = next->path.getLatencySamples();
    // Replaces a change the audio thread has not taken yet.
    delete pending.exchange (next.release(), std::memory_order_acq_rel);
    freeRetired();
    return latency;
}

void SwitchableSignalPath::enter (Stage next, int samples) noexcept
{
    stage = next;
    stageLength = stageLeft = juce::jmax (1, samples);
}

void SwitchableSignalPath::swapPaths() noexcept
{
    // Only the audio thread empties `pending` while audio runs, so there is one to take.
    std::unique_ptr<Holder> old (pending.exchange (nullptr, std::memory_order_acq_rel));
    jassert (old != nullptr);
    old->path.continueFrom (active->path);
    std::swap (active, old);
    // Onto the list. The other side only ever takes the whole list.
    auto* holder = old.release();
    holder->next = retired.load (std::memory_order_relaxed);
    while (! retired.compare_exchange_weak (holder->next, holder, std::memory_order_release, std::memory_order_relaxed)) {}
}

void SwitchableSignalPath::freeRetired() noexcept
{
    for (auto* holder = retired.exchange (nullptr, std::memory_order_acquire); holder != nullptr;)
        delete std::exchange (holder, holder->next);
}

float SwitchableSignalPath::process (juce::AudioBuffer<float>& buffer, int channels,
    const CompressorParameters::Values& compressorValues, const BaParameters::Values& values, LevelMeterPeaks* meters,
    LevelHistory* history) noexcept
{
    const auto samplesFor = [this] (double seconds) { return juce::roundToInt (seconds * audioRate); };
    if (stopped.exchange (false, std::memory_order_acquire))
    {
        // Whatever was fading when the audio stopped is over.
        enter (Stage::running, 0);
        heard = false;
    }
    if (stage == Stage::running && pending.load (std::memory_order_acquire) != nullptr)
    {
        if (heard) enter (Stage::fadingOut, samplesFor (fadeOutSeconds));
        else swapPaths();
    }
    heard = true;
    if (stage == Stage::running)
    {
        const auto peakDb = active->path.process (buffer, channels, compressorValues, values, meters, history);
        channelPeaks = { active->path.getChannelReductionDb (0), active->path.getChannelReductionDb (1) };
        return peakDb;
    }

    auto peakDb = 0.0f;
    channelPeaks = {};
    for (int start = 0; start < buffer.getNumSamples();)
    {
        const auto count = stage == Stage::running ? buffer.getNumSamples() - start : juce::jmin (stageLeft, buffer.getNumSamples() - start);
        std::array<float*, 2> pointers {};
        for (int ch = 0; ch < channels; ++ch)
            pointers[static_cast<std::size_t> (ch)] = buffer.getWritePointer (ch, start);
        juce::AudioBuffer<float> part (pointers.data(), channels, count); // Non-owning: no allocation.
        peakDb = juce::jmax (peakDb, active->path.process (part, channels, compressorValues, values, meters, history));
        for (int ch = 0; ch < 2; ++ch)
            channelPeaks[static_cast<std::size_t> (ch)] = juce::jmax (channelPeaks[static_cast<std::size_t> (ch)], active->path.getChannelReductionDb (ch));
        start += count;
        if (stage == Stage::running) continue;

        const auto gainAt = [this] (int left)
        {
            const auto remaining = static_cast<float> (left) / static_cast<float> (stageLength);
            return stage == Stage::fadingOut ? remaining : stage == Stage::fadingIn ? 1.0f - remaining : 0.0f;
        };
        for (int ch = 0; ch < channels; ++ch)
            part.applyGainRamp (ch, 0, count, gainAt (stageLeft), gainAt (stageLeft - count));
        stageLeft -= count;
        if (stageLeft > 0) continue;
        if (stage == Stage::fadingOut)
        {
            swapPaths();
            // The new path's filters and delays fill first, then its circuits settle.
            enter (Stage::settling, active->path.getLatencySamples() + samplesFor (settleSeconds));
        }
        else if (stage == Stage::settling) enter (Stage::fadingIn, samplesFor (fadeInSeconds));
        else enter (Stage::running, 0);
    }
    return peakDb;
}
