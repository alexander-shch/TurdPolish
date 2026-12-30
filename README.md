# TurdPolish

TurdPolish is an all-in-one microphone processor for VST3 and AU hosts, with a standalone app. It combines a gate, spectral denoise, speech cleanup, visual EQ, dynamics, optional pitch correction, voice effects, reverb, a singing layer and a limiter. Calibrate with your microphone or use Reference Match to suggest settings from a clean recording. Factory and user presets share one pool, with import and export for sharing processing settings.

## Screenshots

![TurdPolish with the active preset and effects summary above the Sound controls disclosure](docs/screenshots/standalone.png)

<details>
<summary>Analyzer and processor screenshots</summary>

### Analyze & compare

![Expanded analyzer showing Before and After controls, gate and compressor traces, and captured calibration readings](docs/screenshots/analyze-and-compare.png)

### Gate with lookahead

![Gate panel with threshold, range, hold, release, and lookahead controls](docs/screenshots/gate.png)

### Denoise

![Denoise panel with the noise reduction amount control](docs/screenshots/denoise.png)

### Visual EQ with frequency zones

![Visual EQ with editable filter points and labeled frequency zones from rumble to air](docs/screenshots/eq.png)

### Compressor

![Compressor panel comparing the original input, compressed signal, and final output after makeup gain](docs/screenshots/compressor.png)

### De-Esser

![De-esser panel with frequency, threshold, ratio, and maximum reduction controls](docs/screenshots/de-esser.png)

### Reverb

![Reverb panel with Size and Dry/Wet sliders](docs/screenshots/reverb.png)

### Limiter

![Limiter panel with the output ceiling control](docs/screenshots/limiter.png)

### Global input and output trim

![Global panel with separate Input Trim and Output Trim controls](docs/screenshots/global.png)

</details>

## Get started

- [Download the latest release](https://github.com/alexander-shch/TurdPolish/releases/latest)
- [Install TurdPolish](docs/INSTALLATION.md)
- [Set up the standalone virtual microphone](docs/STANDALONE.md)
- [Read the user guide](docs/USER_GUIDE.md)

## Documentation

- [Interface reference](docs/INTERFACE_REFERENCE.md)
- [Preset pool and sound controls](docs/sound-controls-and-presets-plan.md)
- [Calibration and reference tuning](docs/CALIBRATION.md)
- [Sessions and A/B comparison](docs/SESSIONS.md)
- [Processing architecture and limitations](docs/ARCHITECTURE.md)
- [Developer guide](docs/DEVELOPER_GUIDE.md)
- [Release process](docs/RELEASING.md)
