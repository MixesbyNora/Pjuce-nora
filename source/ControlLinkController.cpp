#include "ControlLinkController.h"

ControlLinkController::ControlLinkController (juce::AudioProcessorValueTreeState& state)
    : parameters (state), linked (state.getRawParameterValue (CompressorParameters::controlLinkId))
{
    for (std::size_t pair = 0; pair < pairs; ++pair)
    {
        const auto& [first, second] = CompressorParameters::channelPairs[pair];
        for (std::size_t side = 0; side < 2; ++side)
        {
            const auto* id = side == 0 ? first : second;
            controls[side][pair] = state.getParameter (id);
            values[side][pair] = state.getRawParameterValue (id);
            last[side][pair].store (values[side][pair]->load());
            parameters.addParameterListener (id, this);
        }
    }
    for (std::size_t pair = 0; pair < pairs; ++pair)
        for (std::size_t side = 0; side < 2; ++side)
            gestures[side][pair] = std::make_unique<LinkedGesture> (*controls[1 - side][pair], *controls[side][pair]);
    parameters.addParameterListener (CompressorParameters::controlLinkId, this);
    captureOffsets();
    startTimerHz (60);
}

void ControlLinkController::captureOffsets() noexcept
{
    for (std::size_t pair = 0; pair < pairs; ++pair)
        offsets[pair].store (isChoice (pair) ? 0.0f
            : values[1][pair]->load (std::memory_order_relaxed) - values[0][pair]->load (std::memory_order_relaxed), std::memory_order_relaxed);
}

ControlLinkController::~ControlLinkController()
{
    stopTimer();
    for (const auto& [first, second] : CompressorParameters::channelPairs)
    {
        parameters.removeParameterListener (first, this);
        parameters.removeParameterListener (second, this);
    }
    parameters.removeParameterListener (CompressorParameters::controlLinkId, this);
}

void ControlLinkController::parameterChanged (const juce::String& id, float value)
{
    if (id == CompressorParameters::controlLinkId)
    {
        // Linking keeps whatever offset the channels have now: nothing moves.
        for (auto& side : pending)
            for (auto& delta : side) delta.store (0.0f, std::memory_order_relaxed);
        if (value >= 0.5f) captureOffsets();
        return;
    }
    for (std::size_t pair = 0; pair < pairs; ++pair)
        for (std::size_t side = 0; side < 2; ++side)
        {
            const auto& [first, second] = CompressorParameters::channelPairs[pair];
            if (id != (side == 0 ? first : second)) continue;
            const auto delta = value - last[side][pair].exchange (value, std::memory_order_relaxed);
            if (restoring.load (std::memory_order_relaxed)) return;
            // Ignore our own synchronous notification for the partner we are moving.
            if (movingPartner.load (std::memory_order_acquire) && movingSide.load (std::memory_order_relaxed) == static_cast<int> (side)
                && movingPair.load (std::memory_order_relaxed) == static_cast<int> (pair)
                && std::abs (value - movingTarget.load (std::memory_order_relaxed)) < 1.0e-4f)
                return;
            if (linked->load (std::memory_order_relaxed) < 0.5f) return;
            const auto other = 1 - side;
            if (isChoice (pair))
            {
                // The filter and its USER switch are one knob position, so they go together:
                // leaving USER for the filter already under it changes only the switch.
                for (std::size_t half = 0; half < pairs; ++half)
                    if (isChoice (half))
                    {
                        pending[other][half].store (half == pair ? value : values[side][half]->load (std::memory_order_relaxed), std::memory_order_relaxed);
                        copy[other][half].store (true, std::memory_order_release);
                    }
            }
            else
                pending[other][pair].fetch_add (delta, std::memory_order_relaxed);
            return;
        }
}

void ControlLinkController::timerCallback()
{
    if (updating || restoring.load (std::memory_order_relaxed))
        return;
    const juce::ScopedValueSetter<bool> guard (updating, true);
    for (std::size_t pair = 0; pair < pairs; ++pair)
        for (std::size_t side = 0; side < 2; ++side)
        {
            const auto copying = copy[side][pair].exchange (false, std::memory_order_acquire);
            const auto amount = pending[side][pair].exchange (0.0f, std::memory_order_relaxed);
            if (linked->load (std::memory_order_relaxed) < 0.5f || (! copying && std::abs (amount) < 1.0e-6f))
                continue;
            auto* parameter = controls[side][pair];
            const auto range = parameter->getNormalisableRange();
            const auto current = values[side][pair]->load (std::memory_order_relaxed);
            const auto target = range.snapToLegalValue (copying ? amount : current + amount);
            if (std::abs (target - current) < 1.0e-6f) continue;
            movingSide.store (static_cast<int> (side), std::memory_order_relaxed);
            movingPair.store (static_cast<int> (pair), std::memory_order_relaxed);
            movingTarget.store (target, std::memory_order_relaxed);
            movingPartner.store (true, std::memory_order_release);
            gestures[side][pair]->move (target);
            movingPartner.store (false, std::memory_order_release);
        }
    for (auto& side : gestures)
        for (auto& gesture : side) gesture->update();
}

juce::ValueTree ControlLinkController::saveOffsets() const
{
    juce::ValueTree tree ("CONTROL_LINK");
    for (std::size_t pair = 0; pair < pairs; ++pair)
        tree.setProperty (CompressorParameters::channelPairs[pair].second, offsets[pair].load (std::memory_order_relaxed), nullptr);
    return tree;
}

void ControlLinkController::restoreOffsets (const juce::ValueTree& tree) noexcept
{
    if (! tree.isValid()) return;
    // A pair the session predates (Calibration before it was per channel) starts level.
    for (std::size_t pair = 0; pair < pairs; ++pair)
        if (! isChoice (pair))
        {
            const auto* value = tree.getPropertyPointer (CompressorParameters::channelPairs[pair].second);
            offsets[pair].store (value != nullptr ? static_cast<float> (*value) : 0.0f, std::memory_order_relaxed);
        }
}

void ControlLinkController::beginStateRestore() noexcept
{
    restoring.store (true, std::memory_order_relaxed);
    for (auto& side : pending)
        for (auto& delta : side) delta.store (0.0f, std::memory_order_relaxed);
}

void ControlLinkController::endStateRestore() noexcept
{
    for (std::size_t side = 0; side < 2; ++side)
        for (std::size_t pair = 0; pair < pairs; ++pair)
        {
            last[side][pair].store (values[side][pair]->load (std::memory_order_relaxed), std::memory_order_relaxed);
            pending[side][pair].store (0.0f, std::memory_order_relaxed);
            copy[side][pair].store (false, std::memory_order_relaxed);
        }
    captureOffsets();
    restoring.store (false, std::memory_order_relaxed);
}
