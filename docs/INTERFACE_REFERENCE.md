# Interface reference

## Main view

- **Header** includes the logo, **Presets**, **Help**, mic setup or calibration actions, and Windows keyboard-shortcut access when available. **Recalibrate** appears after room-noise and speech takes are stored.
- **Microphone status** shows the live or muted state, current route guidance, and the **Mic check** action in the standalone app.
- **Session card** provides Play or Stop, Loop, Save WAVs, Load WAV, a session waveform and status, plus **Live Monitor** in a plugin host or **Local monitor** in the standalone app.
- **Current preset card** shows the active preset name and enabled effects. Manual changes to a loaded preset append **Modified** to its name.
- **Analyze & compare** opens Reference Match, the analyzer, Before/After playback, level matching, waveform and dynamics views.
- **Sound controls** opens the processing chain. The collapsed view lists enabled modules in processing order. Select a module to open its controls. This header is the only control for opening and closing the chain.
- **Reset** restores processing parameter defaults and clears the active Reference Match while preserving the learned noise profile and live microphone mute state.
- **Footer** shows the sample rate, channel layout and processing state such as live processing, bypass, session playback or no input signal.

## Preset management

The **Presets** menu has one **Available presets** list containing factory and user entries. Factory presets cannot be deleted. **Save current as a new user preset** always creates a separate file, including when the active preset is a factory preset. User presets are stored under `Documents/TurdPolish/Presets`.

**Import shared preset** adds a `.turdpolish` file to the user pool and loads it. **Export current preset for sharing** saves processing settings without learned noise or Reference Match profiles. Import keeps the recipient's local profiles. **Delete user preset** only lists saved user entries. Undo and redo cover parameter changes during the current editor session.

In the standalone app, the default **Ctrl+Alt+F11** shortcut toggles between two selected presets. Open **Keyboard shortcuts** from the app header or tray menu to choose either slot from factory or saved user presets. The assignments are stored in app settings.

## Processor controls

The processing chain has five groups. **Input cleanup** contains Gate, Denoise, Plosive Filter and De-Click. **Tone and dynamics** contains EQ, Dynamic EQ, Compressor and De-Esser. **Finishing** contains Gain Rider, Clarity and Room Echo Reduction. **Effects** contains Pitch Correction, Voice FX and Reverb. A **Singing layer** toggle is available with Voice FX. **Final safety** contains the Limiter.

Each processor has an enable control and its parameter controls. Drag knobs vertically, use arrow keys when a control has focus, double-click a knob to reset it, or double-click its value to type a number. The chain can be reordered within its groups. The Limiter remains last.

The input analyzer shows Before/After, Level match, the live-input or calibration waveform, gate threshold, noise floor, speech level and SNR. During guided calibration, it shows the current take, prompt and waveform. Speech ends with **Done**, with a 30-second limit. Room-noise and loud takes end on a timer or with **Stop & Use**.

The visual EQ includes the four main bands and optional **5 - Mid bell** and **6 - High shelf** bands. Reference Match fits the four main bands. Optional bands remain available for manual shaping.

The [user guide](USER_GUIDE.md) covers the workflow and processor behavior. See [standalone routing](STANDALONE.md) for the Windows tray, virtual microphone and shortcut setup.
