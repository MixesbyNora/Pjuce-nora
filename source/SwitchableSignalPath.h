#pragma once

#include "dsp/BaSignalPath.h"
#include <optional>

// The live signal path, and the change of oversampling while audio runs
// (docs/Oversampling.md). A new factor needs new filters, new circuits and a new
// latency, so the change builds a whole second path off the audio thread and hands
// it over. The audio thread fades the old one out, swaps, lets the new one settle
// silently with the old one's gain reduction, and fades it in: about 40 ms, with
// no click, no lock, no allocation and never two paths' CPU.
class SwitchableSignalPath
{
public:
    SwitchableSignalPath() = default;
    ~SwitchableSignalPath();

    // With audio stopped, as for prepareToPlay. Returns the latency.
    int prepare (double sampleRate, int maximumBlockSize,
        const CompressorParameters::Values&, const BaParameters::Values&);
    // Any thread but the audio thread. Returns the new latency, or nothing when it
    // stays: not prepared yet, or the choice comes to the factor already in use.
    std::optional<int> setOversampling (int choice, const CompressorParameters::Values&, const BaParameters::Values&);
    // The host stopped the audio: a change before it starts again needs no fade.
    void interrupted() noexcept { stopped.store (true, std::memory_order_release); }

    // Audio thread.
    float process (juce::AudioBuffer<float>& buffer, int channels,
        const CompressorParameters::Values&, const BaParameters::Values&, LevelMeterPeaks* meters = nullptr,
        LevelHistory* history = nullptr) noexcept;
    float getChannelReductionDb (int channel) const noexcept { return channelPeaks[static_cast<std::size_t> (channel)]; }
    // The path in use; a change under way counts once it has swapped.
    int getOversamplingFactor() const noexcept { return active->path.getOversamplingFactor(); }

    static constexpr double fadeOutSeconds = 0.005, settleSeconds = 0.02, fadeInSeconds = 0.01;

private:
    enum class Stage { running, fadingOut, settling, fadingIn };
    void enter (Stage, int samples) noexcept;
    void swapPaths() noexcept;
    // Paths given back by the audio thread are freed here, never there.
    void freeRetired() noexcept;

    // Everything but the audio thread takes this.
    juce::CriticalSection changes;
    int choice = OversamplingChoice::automatic, factor = 0, blockSize = 1;
    double rate = 0.0; // 0 until prepared.

    // The hand-over: `pending` goes to the audio thread; the old ones come back on a
    // list, so there is always room for one more and a change never has to wait.
    struct Holder
    {
        BaSignalPath path;
        Holder* next = nullptr;
    };
    std::atomic<Holder*> pending { nullptr }, retired { nullptr };
    std::atomic<bool> stopped { false };
    static_assert (std::atomic<Holder*>::is_always_lock_free);

    // The audio thread's.
    std::unique_ptr<Holder> active = std::make_unique<Holder>();
    Stage stage = Stage::running;
    int stageLength = 1, stageLeft = 0;
    double audioRate = 48000.0;
    bool heard = false; // Any audio since it last started: if not, a change needs no fade.
    std::array<float, 2> channelPeaks {};
};
