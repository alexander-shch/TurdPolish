# Preset Pool and Sound Controls

## Current behavior

Factory presets and saved user presets share one pool. Factory entries cannot be deleted. **Save current as a new user preset** creates a separate `.turdpolish` file under `Documents/TurdPolish/Presets`, including when the active preset is a factory entry.

Five factory presets ship with the application. Their current creative-effect settings are:

| Factory preset | Reverb | Singing layer |
| --- | --- | --- |
| Discord | Off | Off |
| Streaming | On, Size 25%, Dry/Wet 2% | Off |
| Narration | Off | Off |
| Clean speech | Off | Off |
| Singing | Off | On, 55% blend |

The Streaming and Singing assignments were chosen from the prior Small Room and Singing sounds and their factory preset names. Other processing controls remain available for editing.

The current-preset card shows the active preset name and enabled effects. Manual changes keep the preset name and add **Modified**. The **Sound controls** header is the only control for opening and closing detailed controls. Factory presets and loaded user presets update the visible controls.

In the standalone app, **Ctrl+Alt+F11** toggles between two selected presets. Each slot can use a factory or user preset. Slot choices are saved in app settings and can be changed through **Keyboard shortcuts** in the header or tray menu. Fresh settings default to Clean speech and Singing.

## Local and shared preset files

Local user presets save processing parameters with learned noise and Reference Match profiles. Raw calibration takes and session audio are not saved in preset files.

**Export current preset for sharing** writes a `.turdpolish` file containing processing settings only. It omits the learned noise profile, calibration metrics and Reference Match profile. **Import shared preset** adds the file to the user pool and loads its processing settings while preserving the recipient's local learned profiles.

## Verification

- Processor tests cover factory parameter application, preset identity and modification, local profile retention, sharing export contents, import behavior, quick switching, and calibration-flow guards.
- Editor tests cover the compact active-preset and effect summary, the Modified label, and the Sound controls disclosure.
- The Release processor test and standalone targets build successfully. All four registered CTest tests pass.
