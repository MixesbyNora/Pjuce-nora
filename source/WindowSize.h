#pragma once

#include <juce_data_structures/juce_data_structures.h>

// How large the plugin's window is, as a scale of the panel's 1320 pixels (owner,
// 2026-12-29). It belongs to the computer, not the session: every window opens at the size
// last picked on that screen.
namespace WindowSize
{
constexpr auto smallest = 0.5, largest = 1.5, normal = 1.0;

// Room for the host's own title bar and toolbar around the window.
constexpr auto hostRoom = 90;

inline double bounded (double scale) { return std::isfinite (scale) ? juce::jlimit (smallest, largest, scale) : normal; }

// The size picked, or less where the window would not fit on the screen.
inline double fitting (double wanted, juce::Point<int> content, juce::Point<int> screen)
{
    return bounded (std::min ({ wanted, static_cast<double> (screen.x) / std::max (1, content.x), static_cast<double> (screen.y - hostRoom) / std::max (1, content.y) }));
}

// The remembered size, in a small settings file per plugin.
class Memory
{
public:
    explicit Memory (const juce::String& pluginName)
    {
        options.applicationName = pluginName;
        options.folderName = "Beyond Analog";
        options.filenameSuffix = "settings";
        options.osxLibrarySubFolder = "Application Support";
        options.millisecondsBeforeSaving = -1; // Only when asked.
    }

    double load() const
    {
        const juce::PropertiesFile settings (file(), options);
        return bounded (settings.getDoubleValue (key, normal));
    }
    // A host's sandbox may refuse; then the next window opens as this one did.
    void save (double scale) const
    {
        juce::PropertiesFile settings (file(), options);
        settings.setValue (key, bounded (scale));
        settings.save();
    }

    // The tests keep out of the user's own file.
    static juce::File& fileForTests()
    {
        static juce::File other;
        return other;
    }

private:
    juce::File file() const { return fileForTests() != juce::File() ? fileForTests() : options.getDefaultFile(); }

    static constexpr auto key = "windowScale";
    juce::PropertiesFile::Options options;
};
}
