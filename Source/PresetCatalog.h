#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <vector>

namespace turdpolish
{
inline juce::File userPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("TurdPolish").getChildFile ("Presets");
}

inline std::vector<juce::File> listUserPresetFiles()
{
    std::vector<juce::File> files;
    const auto folder = userPresetDirectory();
    if (! folder.isDirectory()) return files;
    juce::Array<juce::File> found;
    folder.findChildFiles (found, juce::File::findFiles, false, "*.turdpolish");
    files.assign (found.begin(), found.end());
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileName().compareIgnoreCase (b.getFileName()) < 0;
    });
    return files;
}

inline juce::String factoryPresetId (int index)
{
    return "factory:" + juce::String (index);
}

inline juce::String userPresetId (const juce::File& file)
{
    return "user:" + file.getFullPathName();
}
} // namespace turdpolish
