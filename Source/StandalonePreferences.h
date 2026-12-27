#pragma once

#include <juce_core/juce_core.h>

namespace turdpolish::standalone
{

inline constexpr const char* startupRegistryValue =
    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run\\TurdPolish";

inline juce::String startupCommandFor (const juce::File& executable)
{
    return juce::String ("\"") + executable.getFullPathName() + "\" --background";
}

inline bool shouldHideOnClose (bool minimiseOnClose, bool trayAvailable) noexcept
{
    return minimiseOnClose && trayAvailable;
}

} // namespace turdpolish::standalone
