# Interface reference

## Main console shell

- **Header** houses the TurdPolish logo and build version, **Live / Muted** toggle (standalone), **Options**, **Calibrate**, **Recalibrate** (once noise and speech takes exist in RAM), **Local** monitoring (standalone) or **Live Monitor** (plugin), and **Bypass**.
- **Utility row** below the header displays the active **route pill** (`Input → Output`, with hover tooltip), the unified **Preset** chooser (`Factory` and `User` presets, appending **Modified** after manual edits), quick-switch slots **1** and **2** (**Ctrl+Alt+F11** in standalone), plus **Signal**, **Shortcuts**, **Help**, and **Reset**.
- **Session Audition** stays visible in the upper console shell with **Play / Stop**, **Loop**, **Before / After**, **Level match**, **Voice test**, **Load WAV**, and **Save WAVs**, plus the session waveform and playhead.
- **Calibration & Reference Match cards** sit beneath the waveform in four equal-height metric cards: **Captured Noise**, **Captured Speech**, **Calibration SNR**, and **Reference Match** (**Open**).
- **Live meters & dynamics scope** display **Input**, **Output**, **Gain reduction** (using shared green/amber/red threshold zones), **Loudness** (integrated LUFS / estimated true peak), and the live dynamics scope with threshold lines. Empty/no-input, live processing, and session audition states are visually distinct.
- **Sound controls** expands or collapses the **horizontal signal chain** strip and full-width processor inspector below.
- **Footer** shows the sample rate, channel layout, latency, take lifetime (`Takes in RAM`), and live/bypass/audition processing status.

## Preset management

The **Preset** chooser combines factory and user entries in one pool. Factory presets cannot be deleted. **Save current as a new user preset** always creates a separate file under `Documents/TurdPolish/Presets`, including when the active preset is a factory preset.

**Import shared preset** adds a `.turdpolish` file to the user pool and loads it. **Export current preset for sharing** saves processing settings without learned noise or Reference Match profiles. Import keeps the recipient's local profiles. **Delete user preset** only lists saved user entries. Undo and redo cover parameter changes during the current editor session.

In the standalone app, **Ctrl+Alt+F11** toggles between the two presets assigned to slots **1** and **2**. Choose either slot from the header chooser or **Shortcuts** dialog. Assignments are stored in app settings.

## Horizontal signal chain & processor controls

The console organizes all 15 processors into **four user-facing groups**:

1. **Cleanup**: Gate, Denoise, Plosive Filter *(optional)*, De-Click *(optional)*, Room Echo Reduction *(optional)*
2. **Tone & Dynamics**: EQ, Dynamic EQ *(optional)*, Compressor, De-Esser, Gain Rider *(optional)*, Clarity *(optional)*
3. **Creative**: Pitch Correction *(optional)*, Voice FX *(optional)*, Reverb *(optional)*
4. **Safety**: Limiter *(always pinned last)*

- **Default chain (6 modules)**: **Gate**, **Denoise**, **EQ**, **Compressor**, **De-Esser**, and **Limiter** start inserted.
- **Optional modules (9 modules via `+`)**: Click the always-visible **+** button on the signal chain bar (or press **A**) to add an optional processor in its recommended slot, or hover any arrow between two tabs to reveal the **+** insertion connector and insert **Plosive Filter**, **De-Click**, **Dynamic EQ**, **Gain Rider**, **Clarity**, **Room Echo Reduction**, **Pitch Correction**, **Voice FX**, or **Reverb** at that exact slot.
- **Docked right controls**: **Global** (Input Trim and Output Trim), **ORDER** (keyboard-accessible ordering popup), and **Reset** (restore default order) sit docked at the right edge of the horizontal chain strip.
- **Membership vs. bypass**: Each module has an **Enabled** switch. Turning **Enabled** off bypasses DSP while keeping the tab visible with a hollow/dimmed status dot. Removing a module via its hover remove control bypasses it and returns it to the **+** menu.
- **Cross-group drag reordering**: Drag any non-Limiter tab horizontally across groups ahead of the pinned **Limiter**. Unconventional orders display a warning and quick reset action.
- **Knobs & values**: Drag knobs vertically, use arrow keys when focused, double-click a knob to reset it, or double-click its value readout to type a number.

The **Visual EQ** includes the four main bands and optional **5 - Mid bell** and **6 - High shelf** bands. Reference Match fits the four main bands; optional bands remain under manual control. The **De-Esser** displays its attenuation graph directly above its four dials (**Frequency**, **Threshold**, **Ratio**, and **Max Reduction**) with 2–12 kHz frequency ticks, 0 to -12 dB attenuation ticks, and live gain-reduction readout.

The [user guide](USER_GUIDE.md) covers the workflow and processor behavior. See [standalone routing](STANDALONE.md) for the Windows tray, virtual microphone and shortcut setup.
