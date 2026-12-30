# Simple Sounds and preset shortcuts

## Status

This proposal is superseded. It described a separate Natural, Small Room and Singing selector with Simple and Advanced modes. Product review clarified that the old adjacent button only opened or closed Sound controls. The current UI has no Simple or Advanced mode and no separate sound-preset family.

## Current behavior

- Sound FX settings are part of the factory presets. Factory and user presets appear in one pool, and factory entries cannot be deleted.
- Saving the current settings creates a new user preset. Local presets can contain learned noise and Reference Match profiles.
- Shared preset exports contain processing settings and omit learned profiles and calibration metrics. Import preserves the recipient's local profiles.
- The active preset card shows the preset name and enabled effects. Manual changes append **Modified**.
- The **Sound controls** header is the only control for opening and closing detailed controls.
- In the standalone app, **Ctrl+Alt+F11** toggles between two selected factory or user presets. Both assignments are configurable in the Keyboard shortcuts menu.

See [Preset Pool and Sound Controls](sound-controls-and-presets-plan.md) for implementation details, [the user guide](USER_GUIDE.md) for current controls, and [the standalone guide](STANDALONE.md) for preset switching and sharing.
