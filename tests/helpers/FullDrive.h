#pragma once
#include <PluginProcessor.h>

// The drive the stages were tested at while it was the default: Headroom 14 dB and both
// drives at 50 %, which saturates every tube and iron. The defaults since 2026-12-27 are
// 22 dB cleaner, too clean to show a click, a thump or a solver under load.
inline void setFullDrive (PluginProcessor& processor)
{
    for (const auto& [id, value] : { std::pair { "headroom", 14.0f }, std::pair { "tubeDrive", 50.0f }, std::pair { "xfrmDrive", 50.0f } })
    {
        auto& p = processor.getRangedParameter (id);
        p.setValueNotifyingHost (p.convertTo0to1 (value));
    }
}

// And compressing as it did by default, at a threshold of -18 dB (0 since 2026-12-27).
// Channel 2 follows through the control link.
inline void setFullDriveAndThreshold (PluginProcessor& processor)
{
    setFullDrive (processor);
    auto& p = processor.getRangedParameter (CompressorParameters::threshold.id);
    p.setValueNotifyingHost (p.convertTo0to1 (-18.0f));
}
