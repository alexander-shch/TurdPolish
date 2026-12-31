# TurdPolish

TurdPolish is an all-in-one, 15-processor microphone console for VST3 and AU hosts, with a Windows standalone app and optional VB-CABLE virtual mic routing. Its horizontal signal chain starts with 6 core processors (**Gate**, **Denoise**, **EQ**, **Compressor**, **De-Esser**, and the pinned **Limiter**) and lets you insert 9 optional cleanup, tone, and creative processors from the **+** menu, reorder modules across groups by dragging, and toggle bypass independently of chain membership. Run 3-take guided calibration (room noise, normal speech, and an optional loud take), audition **Before & After** in Session Audition, use Reference Match against a clean sample, and switch between two favorites from one unified factory/user preset pool with **Ctrl+Alt+F11**.

## Screenshots

![TurdPolish voice console with header controls, Session Audition, live meters, calibration metrics, and horizontal processing chain](docs/screenshots/standalone.png)

<details>
<summary>Session Audition and processor screenshots</summary>

### Session Audition & live dynamics

![Session Audition playback with Before and After controls, level match, calibration cards, live meters, and horizontal chain](docs/screenshots/analyze-and-compare.png)

### Gate with lookahead

![Gate inspector with threshold, hysteresis, range, attack, hold, release, lookahead, and sidechain HPF controls](docs/screenshots/gate.png)

### Denoise

![Denoise inspector with noise mode selection and reduction amount control](docs/screenshots/denoise.png)

### Visual EQ with frequency zones

![Visual EQ with editable filter points and labeled frequency zones from rumble to air](docs/screenshots/eq.png)

### Compressor

![Compressor inspector comparing the original input, compressed signal, and final output after makeup gain](docs/screenshots/compressor.png)

### De-Esser

![De-Esser inspector with attenuation graph above frequency, threshold, ratio, and maximum reduction controls](docs/screenshots/de-esser.png)

### Reverb

![Reverb inspector with Size and Dry/Wet sliders](docs/screenshots/reverb.png)

### Limiter

![Limiter inspector with the output ceiling control](docs/screenshots/limiter.png)

### Global input and output trim

![Global panel with separate Input Trim and Output Trim controls alongside the horizontal chain](docs/screenshots/global.png)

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
