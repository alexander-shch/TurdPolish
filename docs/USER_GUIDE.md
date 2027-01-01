# TurdPolish user guide

TurdPolish processes a microphone signal in a VST3 or AU host, or in the standalone app. Calibrate it with your own microphone, audition the result, then adjust the processing to taste.

For Discord and other Windows apps that select a microphone device, see
[standalone microphone routing](STANDALONE.md).

## Get started

1. Add TurdPolish to your microphone's effects chain in a compatible host. On Windows, install the entire `TurdPolish.vst3` bundle in `C:\Program Files\Common Files\VST3` and rescan plugins if needed.
2. Set your microphone to a comfortable recording level and avoid clipping. The Windows standalone app connects your devices automatically and shows the microphone name to select in your receiving app.
3. Press **Calibrate** to start the guided calibration. First record **room noise** for about 4 seconds. Stay quiet and keep the same mic gain you'll use for speech. Then read the **normal speech** script at your own pace, 15–30 cm from the mic, and click **Done** when finished. The speech recording stops automatically at 30 seconds. Finally, capture the optional **loud take** for about 5 seconds or choose **Skip Loud**. You can also choose **Retake Noise** or **Retake Speech** at this step.
4. Once analysis finishes, press **Play** in **Session Audition** and switch **Before** and **After** to hear the result. Use **Level match** for a loudness-matched comparison. Open **Sound controls** to inspect or edit the horizontal signal chain. When your room, microphone position or interface gain changes, retake the affected take and press **Recalibrate** (it re-runs analysis from the stored takes without recording again, and re-applies Reference Match if you loaded a reference sample).

The **Session Audition** card, four calibration/Reference Match metric cards, live input/output meters, gain reduction bar, and dynamics scope stay visible in the upper console shell. Click **Sound controls** to open or close the horizontal signal chain and full-width processor inspector below them.

## Header and meters

- **Live / Muted** and **Route pill**: In the standalone app, click **Live** to stop the live feed and **Muted** to resume it. The route pill beside the header displays the active input and output devices (hover for routing details).
- **Options** and **Local / Bypass**: Access microphone/host options, **Local** monitoring (standalone) or **Live Monitor** (plugin), and **Bypass** for latency-aligned live bypass.
- **Presets** and quick-switch slots (**1** / **2**): The header preset chooser opens the shared factory and user preset pool, save, import, export, delete, undo and redo actions. Assign any two presets to slots **1** and **2** to toggle between them with **Ctrl+Alt+F11** in the standalone app. Editing a loaded preset keeps its name and appends **Modified**.
- **Signal**, **Shortcuts**, **Help**, and **Reset**: **Signal** opens live Signal Check on Windows. **Shortcuts** configures the global mute and preset-switch shortcuts. **Help** opens this guide and **Check for updates** (manual download from GitHub Releases; contacts GitHub only when chosen). **Reset** restores processing parameter defaults and clears the active Reference Match while preserving the learned noise profile and live microphone mute state.
- **Save current as a new user preset** creates a new `.turdpolish` file under `Documents/TurdPolish/Presets`, including when the active preset is a factory preset. A local preset stores processing parameters and learned noise and Reference Match profiles. Raw calibration takes and session audio are not saved in the preset. **Delete user preset** only removes user entries.
- **Import shared preset** adds a shared `.turdpolish` file to the pool and loads its processing settings. Imported shares keep the recipient's learned noise and Reference Match profiles. **Export current preset for sharing** omits those local profiles and calibration metrics. Use **Save WAVs** separately to keep captured audio.
- Undo and redo cover parameter changes during the current editor session. They do not restore captured audio, calibration takes or learned profiles.
- **Calibrate** runs guided calibration for room noise, normal speech and an optional loud take. During capture it reads **Done** for speech and **Stop & Use** for the timed takes. The resulting settings and noise profile are saved with the host's plugin state; the raw takes stay in memory only and are not saved, so they do not survive a state reload or sample-rate change. A failed take or analysis leaves the previous result in place and shows the reason in the Session Audition area.
- **Recalibrate** re-runs calibration from the takes already stored in memory, without recording again. It appears once the room noise and speech takes exist. If a Reference Match sample is loaded it is re-applied to the new calibration; otherwise the calibrated values stand alone.
- The **Input**, **Output**, and **Gain reduction** meters use consistent green/amber/red threshold zones. The footer shows the sample rate, channel layout, latency, take status, and live processing state.

## Session Audition and dynamics scope

- **Play** / **Stop** auditions the most recent calibration session: your stored takes joined in order (room noise, normal speech, then the optional loud take if captured), separated by 250 ms of silence. **Loop** repeats it, and the playhead follows playback.
- **Voice test** records up to five seconds directly for quick Before/After comparison without running full calibration.
- **Before** plays the raw recording. **After** plays the processed recording. **Level match** brings Before and After to similar loudness during session playback; turn it off to hear the actual output level difference.
- **Load WAV** imports a raw audio file to audition, and **Save WAVs** writes the raw and processed pair to `Documents/TurdPolish/Sessions`. Sessions are held in memory and replaced by the next successful calibration.
- **Dynamics scope** shows live input peak, gate detector level, and compressor input peak, with dotted lines marking thresholds for enabled processors. When no audio is present or session playback is active, the view truthfully distinguishes idle, live, and audition states.
- **Captured noise**, **Captured speech**, and **Calibration SNR** cards display measurements from the calibration takes (or indicate when parameters were restored without takes in RAM).
- **Output** shows the processed peak after live mute or session playback. **< -90 dBFS** means the peak is below the meter's display range. **Gain reduction** sums compressor, de-esser, and limiter attenuation; gate attenuation is shown in the dynamics scope.
- Adjusting parameters rerenders the processed session in the background while keeping the previous render audible until the new one is ready.

## Reference Match

Reference Match suggests tonal and dynamics settings using a clean reference recording as a guide. Your microphone remains the audio source.

1. Click **Open** on the **Reference Match** metric card inside **Session Audition**, and choose a clean mono WAV, FLAC or AIFF at the same sample rate as your mic session. Use clear speech without music, game sounds or clipping. If your calibration is saved but the session is gone, Reference Match offers to record eight seconds of your voice or load a saved raw WAV. Both options keep the existing calibration.
2. Open the **Curve** view to compare the reference, input, and predicted EQ response. Select the EQ module to adjust the bands manually.
3. Use **Match Amount** to blend the suggested settings with your calibrated settings. At 0% the reference adjustment is removed. At 100% the full suggested adjustment is applied.
4. **Bypass** temporarily removes the reference adjustment so you can hear the calibrated chain. The Before/After comparison controls the whole chain independently.
5. **Profile** loads or saves a versioned JSON reference profile, or choose **Clear Reference Match** to remove the active match and its retained source. Clearing restores your calibrated chain without recording or recalibrating. Use **Presets** to save local settings with their profiles or export processing settings for sharing. Check any warnings about invalid or corrected values.

If the reference is noisy, heavily compressed or clipped, the match may be unreliable or rejected. Try a cleaner recording. The match does not replace the noise profile captured from your microphone. The decoded reference sample is kept in memory while the plugin is open, so pressing **Recalibrate** re-applies the match to the freshly calibrated chain without picking the file again.

## Processing Chain

Open **Sound controls** to reveal the horizontal signal chain strip above the full-width processor inspector. **Global**, **ORDER**, and **Reset** are docked to the right side of the strip.

The chain is organized into **four user-facing groups**:

1. **Cleanup**: Gate, Denoise, Plosive Filter *(optional)*, De-Click *(optional)*, Room Echo Reduction *(optional)*
2. **Tone & Dynamics**: EQ, Dynamic EQ *(optional)*, Compressor, De-Esser, Gain Rider *(optional)*, Clarity *(optional)*
3. **Creative**: Pitch Correction *(optional)*, Voice FX *(optional)*, Reverb *(optional)*
4. **Safety**: Limiter *(always pinned last)*

- **Default chain (6 modules)**: **Gate**, **Denoise**, **EQ**, **Compressor**, **De-Esser**, and **Limiter** start inserted in the chain.
- **Optional modules (9 modules via `+`)**: Click the always-visible **+** button on the signal chain bar (or press **A**) to add an optional processor in its recommended slot, or hover any arrow between two tabs to reveal the **+** insertion connector and add **Plosive Filter**, **De-Click**, **Dynamic EQ**, **Gain Rider**, **Clarity**, **Room Echo Reduction**, **Pitch Correction**, **Voice FX**, or **Reverb** at that exact slot.
- **Bypass vs. Remove**: Toggling **Enabled** off bypasses a processor while keeping its tab in the chain with a hollow/dimmed status dot. Removing a module (via its hover remove control) bypasses it and returns it to the **+** menu.
- **Cross-group reordering**: Drag module tabs horizontally anywhere ahead of the pinned **Limiter** (or use the **ORDER** menu and keyboard controls). Unconventional orders show a subtle notice with a one-click **Reset** order option.
- **Knobs & values**: Drag knobs vertically, use arrow keys when focused, double-click a knob to reset it, or double-click its value readout to type a number.

### Gate

The gate reduces sound between phrases. Set **Threshold** near the level where speech should open the gate. **Hysteresis** keeps the closing threshold below the opening threshold. **Range** sets how much the closed gate attenuates. **Attack**, **Hold** and **Release** control how it opens and closes. **Lookahead** delays the audio so the gate can open in advance. **Sidechain HPF** filters low frequencies from the detector to reduce false openings from rumble.

When guided calibration detects clicks in the room noise take, it uses their level to set both the opening threshold and the closed Range. The Range calculation allows for input trim and compressor makeup.

If word beginnings or endings disappear, lower the threshold or increase hold and release. In the dynamics scope, compare the **Gate detector** trace with the opening and closing threshold lines. When **Closed**, the displayed reduction should match **Range**. Compressor makeup gain comes later and can raise the level of any audio the closed gate still passes.

### Denoise

Denoise estimates a noise floor automatically when no calibration profile is available. A captured profile can improve consistency in a stable room. Raise **Amount** for more reduction. Lower it if speech sounds watery or metallic.

**Noise mode** selects Balanced, Fan, Keyboard or Room. These modes weight the learned spectral profile by frequency. Keyboard mode also works best with a clean noise capture containing representative key clicks.

### Plosive Filter

Optional (`+` menu). Reduces low-frequency bursts from P and B sounds. Increase Amount gradually and check that low notes remain natural.

### De-Click

Optional (`+` menu). Suppresses isolated sample spikes. Sensitivity controls how readily a spike is replaced. High settings may soften bright consonants.

### Clarity

Optional (`+` menu). Adds a gentle high-frequency presence boost. Use a light setting if the voice already sounds bright.

### Room Echo Reduction

Optional (`+` menu). Reduces the level of decaying tails using a short and long envelope comparison. This can help mild room reflections. It cannot fully remove reverberation from a recording.

### Pitch Correction

Optional (`+` menu, enabled in the **Singing** factory preset). For monophonic singing, select a key, scale and correction strength. Chromatic mode allows every note. Enabling correction adds 40 ms of nominal latency, which is reported to the host. Unvoiced or uncertain input is left at its delayed original pitch.

### Voice FX

Optional (`+` menu). Choose Radio, Telephone, Robot or Cinematic and adjust Mix. Off leaves the voice unchanged. Pitch Correction and Voice FX can be used together.

### EQ

The high-pass filter (**HPF**) removes low-frequency energy below its cutoff. The four main bell bands adjust the tone at a chosen frequency. **Gain** boosts or cuts, **Frequency** moves the center, and **Q** controls width. A higher Q makes a narrower adjustment.

Select a band in the menu or click its dot on the graph. Drag a dot horizontally to change frequency and vertically to change gain. The labels above the graph describe common sound regions such as rumble, boxiness, nasal tone, presence and air. Their boundaries are approximate.

The optional **5 - Mid bell** and **6 - High shelf** provide extra manual shaping. Enable them individually. The shelf affects frequencies above its transition. Reference Match fits the four main bands; the optional bands remain under manual control.

### Dynamic EQ

Optional (`+` menu). A downward dynamic bell cuts a frequency range only when the band detector exceeds **Threshold**. Set **Frequency** to the troublesome area and **Q** to its width. **Max cut** limits the attenuation. For a starting point, try 350 Hz and 2–4 dB of cut for intermittent low-mid buildup. The detector measures the band before the cut, in dBFS.

### Gain Rider

Optional (`+` menu). The rider slowly adjusts the overall level toward **Target**, measured as RMS dBFS. **Max gain** limits both boost and cut. **Response** controls how slowly the gain follows speech, with faster reduction than boost. **Noise floor** prevents the rider from turning up quiet background sound. It holds its gain through short pauses and gradually returns to unity in silence. Try a target of -18 dBFS, a 6 dB limit and a 1.5 s response.

### Compressor

The compressor reduces louder passages. **Threshold** sets the level where compression begins, **Ratio** sets the strength, and **Knee** softens the transition. **Attack** and **Release** control how quickly gain reduction changes. **Makeup** adds level afterward. Watch the gain reduction meter and the dynamics threshold while adjusting.

When the gate is active, TurdPolish slows compressor recovery briefly during Gate Hold and the audible part of the closing fade. This helps keep background hiss from swelling between phrases. Once the gate has turned the signal well down, or speech returns, normal compressor recovery resumes.

Open the **Compressor** inspector and turn **Ratio** to see how the response changes. A steady input well below the threshold keeps its level before makeup gain. Above the threshold, a higher ratio flattens the curve. Turn **Makeup** to see the final output lift relative to both the compressed curve and the original input.

### De-Esser

The de-esser reduces harsh s and sh sounds. The attenuation graph sits directly above its four dials (**Frequency**, **Threshold**, **Ratio**, and **Max Reduction**) with live gain-reduction readout and 2–12 kHz frequency ticks. Lower the reduction if speech starts to sound lispy.

### Reverb

Optional (`+` menu, enabled in the **Streaming** factory preset). Short room ambience, off by default. Enable it and start with **Dry/Wet** at 5%. Raise **Size** for a slightly longer decay. **Dry/Wet** ranges from 0% to 12% to keep the effect subtle.

### Limiter

The lookahead limiter controls final peaks and stays pinned at the end of the chain. **Ceiling** sets the maximum output level in dBFS while the limiter is enabled. If it is working constantly, lower Output Trim or compressor makeup.

### Global

Click **Global** on the right side of the horizontal chain strip to adjust **Input Trim** (level entering the chain before the gate and compressor) and **Output Trim** (level just before the reverb and final limiter).

## Loudness and activity

The Loudness tile shows integrated LUFS and an estimated four-times oversampled true peak. Click the meter card to reset the accumulated readings. These are monitoring estimates and are not a certified loudness measurement.

## Microphone profiles on Windows

Right-click the tray icon and open **Virtual microphone setup → Microphone profiles**. Save or load settings for the current input device there. Enable **Auto restore on microphone change** to save the previous device's settings and restore a saved profile for the newly selected device. Automatic restoration preserves the live mute and A/B selection. Profiles are stored in the standalone app settings.

## Troubleshooting

- **No sound or calibration fails** Check the host's input routing, whether the host is processing the plugin, and the standalone input mute setting. The room noise take needs signal above digital silence at the same gain as the speech take; the speech take needs at least 1 s of normal speech; a loud take is rejected if it clips - lower the interface gain and retake it, or skip it. If a take went wrong, use **Retake Noise / Retake Speech / Retake Loud** in the loud-take step and analyze again.
- **Recalibrate is missing or greyed out** It needs both the room noise and the normal speech takes in memory. Capture them with **Calibrate** (stored takes are cleared by loading a project/state, changing the sample rate, or **Reset**).
- **The reference curve or settings seem unchanged** Confirm that matching completed, Reference Match Bypass is off and Match Amount is above 0%. Enable EQ to see its contribution to the predicted curve.
