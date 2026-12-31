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

inline bool shouldOverrideBackgroundForFirstSetup (bool smokeTest,
                                                   bool backgroundLaunch,
                                                   bool postInstallFlagPresent,
                                                   bool hasSavedCalibration,
                                                   bool autoCalibrationDismissed) noexcept
{
    return ! smokeTest
        && backgroundLaunch
        && postInstallFlagPresent
        && ! hasSavedCalibration
        && ! autoCalibrationDismissed;
}

inline bool shouldAutoStartCalibration (bool smokeTest,
                                        bool effectiveBackgroundLaunch,
                                        bool windowVisible,
                                        bool armed,
                                        bool micSetupReady,
                                        bool workingAudio,
                                        bool inputMuted) noexcept
{
    return ! smokeTest
        && ! effectiveBackgroundLaunch
        && windowVisible
        && armed
        && micSetupReady
        && workingAudio
        && ! inputMuted;
}

} // namespace turdpolish::standalone
