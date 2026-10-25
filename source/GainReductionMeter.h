#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Message-thread display component. It receives only a dB reading and owns no
// processor reference, parameter attachments, or audio-thread state.
class GainReductionMeter : public juce::Component
{
public:
    void setGainReductionDb (float reductionDb);
    // The channel shown in the title (Left/Right, or Mid/Side in the M/S modes).
    void setChannelName (const juce::String& name);
    juce::String getChannelName() const { return channelName; }
    void paint (juce::Graphics& graphics) override;

private:
    juce::String channelName;
    float currentDb = 0.0f;
    float displayedDb = 0.0f;
    float peakDb = 0.0f;
    double lastUpdateMs = juce::Time::getMillisecondCounterHiRes();
    double peakHoldUntilMs = 0.0;
};
