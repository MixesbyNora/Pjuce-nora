#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// The host gesture of a control that a link moves. While the user holds the leader,
// the partner stays held too: one grab and one release per drag, not a pair for every
// step (hosts may save undo state or write automation for each). Moves that come
// without a held leader (automation, mouse wheel) are complete gestures of their own.
// Message thread only, except the leader's gesture callback.
class LinkedGesture : private juce::AudioProcessorParameter::Listener
{
public:
    LinkedGesture (juce::RangedAudioParameter& leaderToFollow, juce::RangedAudioParameter& partnerToMove)
        : leader (leaderToFollow), partner (partnerToMove)
    {
        leader.addListener (this);
    }

    ~LinkedGesture() override
    {
        leader.removeListener (this);
        release();
    }

    void move (float value)
    {
        if (! open)
        {
            open = true;
            partner.beginChangeGesture();
        }
        partner.setValueNotifyingHost (partner.convertTo0to1 (value));
    }

    // Call after applying the pending moves: lets go once the leader has been let go.
    void update()
    {
        if (! leaderHeld.load (std::memory_order_relaxed))
            release();
    }

private:
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override { leaderHeld.store (starting, std::memory_order_relaxed); }

    void release()
    {
        if (! open) return;
        open = false;
        partner.endChangeGesture();
    }

    juce::RangedAudioParameter& leader;
    juce::RangedAudioParameter& partner;
    std::atomic<bool> leaderHeld { false };
    bool open = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LinkedGesture)
};
