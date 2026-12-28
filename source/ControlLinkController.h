#pragma once

#include "CompressorParameters.h"
#include "LinkedGesture.h"
#include <juce_audio_processors/juce_audio_processors.h>

// The control link (owner decision 2026-10-24, docs/ChannelMode.md): with Control
// Link on, moving one channel's compressor control moves the other channel's by
// the same amount, so an offset between them is kept (clamped at the ends). SC
// Filter, a choice, is copied together with its USER switch. Parameter callbacks only
// record deltas in lock-free atomics; a message-thread timer moves the partners with host gestures, as the
// IN/OUT link does. The audio thread does not wait for it: while linked it takes
// channel 2 as channel 1 plus the kept offset (offset()), so linking is immediate
// and deterministic, also offline. The offset is captured when the link is turned
// on and when a session loads, and survives clamping at either end.
class ControlLinkController : private juce::AudioProcessorValueTreeState::Listener, private juce::Timer
{
public:
    explicit ControlLinkController (juce::AudioProcessorValueTreeState& state);
    ~ControlLinkController() override;
    void beginStateRestore() noexcept;
    void endStateRestore() noexcept;
    // Channel 2 minus channel 1 for a pair (0 for the choices).
    float offset (std::size_t pair) const noexcept { return offsets[pair].load (std::memory_order_relaxed); }
    // The offsets are saved with the session, so a reload links exactly as before
    // even if channel 2's displayed values had not caught up.
    juce::ValueTree saveOffsets() const;
    void restoreOffsets (const juce::ValueTree&) noexcept;

private:
    static constexpr std::size_t pairs = CompressorParameters::channelPairs.size();
    void parameterChanged (const juce::String& id, float value) override;
    void timerCallback() override;
    void captureOffsets() noexcept;
    bool isChoice (std::size_t pair) const noexcept { return pair == 5 || pair == 8; } // scFilter, scUser

    juce::AudioProcessorValueTreeState& parameters;
    std::array<std::array<juce::RangedAudioParameter*, pairs>, 2> controls {};
    std::array<std::array<const std::atomic<float>*, pairs>, 2> values {};
    std::array<std::array<std::unique_ptr<LinkedGesture>, pairs>, 2> gestures; // Moving that side.
    const std::atomic<float>* linked = nullptr;
    std::array<std::array<std::atomic<float>, pairs>, 2> last {}, pending {};
    std::array<std::array<std::atomic<bool>, pairs>, 2> copy {};
    std::array<std::atomic<float>, pairs> offsets {};
    std::atomic<bool> movingPartner { false }, restoring { false };
    std::atomic<int> movingSide { 0 }, movingPair { 0 };
    std::atomic<float> movingTarget { 0.0f };
    bool updating = false;
};
