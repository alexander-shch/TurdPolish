# TurdPolish Voice Console — UI Design System & Specification

**Target Implementation:** JUCE (`Source/PluginEditor.*`, `LookAndFeel`) / Standalone & VST3/AU
**Visual Grammar:** Matte dark-studio console with strict single-accent amber hierarchy
**Reference Version:** v1.2 Redesign

---

## 1. Core Principles

1. **Single-Accent Discipline:** Amber (`#F2992E`) is reserved strictly for active signal, engaged DSP modules, live routing state, and primary actions (`Calibrate`, `Play`, `After`). Everything else remains monochrome slate.
2. **Depth via Borders, Not Shadows:** Use subtle luminance steps (`#111317` → `#181B21` → `#1F232B`) paired with crisp `1px` borders (`#2C323E`). Avoid heavy drop shadows.
3. **Tabular Numerics Everywhere:** All dBFS, LUFS, Hz, ms, Q, and time readouts must use monospace or tabular lining figures so values never jitter horizontally during live audio playback.
4. **Strict State Ownership:** Never duplicate A/B auditioning or bypass toggles across multiple cards.

---

## 2. Color Tokens & Alpha Values

### Surfaces & Borders

| Token | Hex | Alpha / Opacity | RGBA | Usage |
| :--- | :--- | :--- | :--- | :--- |
| `bg-canvas` | `#111317` | `100%` (`1.00`) | `rgba(17, 19, 23, 1.00)` | Outer window shell, recessed meter tracks, knob value wells |
| `bg-panel` | `#181B21` | `100%` (`1.00`) | `rgba(24, 27, 33, 1.00)` | Top bars, Session Audition card, Sound Controls container, Modal card |
| `bg-elevated` | `#1F232B` | `100%` (`1.00`) | `rgba(31, 35, 43, 1.00)` | Secondary buttons, knob caps, dropdowns, preset pills |
| `bg-hover` | `#262B35` | `100%` (`1.00`) | `rgba(38, 43, 53, 1.00)` | Hovered list rows, hovered secondary buttons, disabled CTA fill |
| `bg-modal-scrim` | `#0B0C0F` | `78%` (`0.78`) | `rgba(11, 12, 15, 0.78)` | Full-window backdrop dimmer behind Guided Calibration Modal |
| `border-subtle` | `#2C323E` | `100%` (`1.00`) | `rgba(44, 50, 62, 1.00)` | Card outlines, section dividers, meter tracks, default buttons |
| `border-grid` | `#2C323E` | `45%` (`0.45`) | `rgba(44, 50, 62, 0.45)` | EQ & Dynamics scope internal gridlines |
| `border-active` | `#5C4326` | `100%` (`1.00`) | `rgba(92, 67, 38, 1.00)` | Selected DSP chain row, focused input well, active processor card |

### Text & Iconography

| Token | Hex | Alpha / Opacity | RGBA | Usage |
| :--- | :--- | :--- | :--- | :--- |
| `text-primary` | `#E6E8EC` | `100%` (`1.00`) | `rgba(230, 232, 236, 1.00)` | Headings, active readouts, module titles, active buttons |
| `text-secondary` | `#9AA2B1` | `100%` (`1.00`) | `rgba(154, 162, 177, 1.00)` | Labels, inactive controls, module descriptions |
| `text-muted` | `#636B7A` | `100%` (`1.00`) | `rgba(99, 107, 122, 1.00)` | Group headers (`CLEANUP`, `SAFETY`), timestamps, footer diagnostics |
| `text-on-amber` | `#111317` | `100%` (`1.00`) | `rgba(17, 19, 23, 1.00)` | Text & icons placed on solid `#F2992E` primary buttons |
| `text-disabled` | `#636B7A` | `60%` (`0.60`) | `rgba(99, 107, 122, 0.60)` | Disabled button labels, bypassed module names |

### Accents & Telemetry

| Token | Hex | Alpha / Opacity | RGBA | Usage |
| :--- | :--- | :--- | :--- | :--- |
| `accent-amber` | `#F2992E` | `100%` (`1.00`) | `rgba(242, 153, 46, 1.00)` | Primary CTAs, active toggles, knob arcs, EQ curve, active LEDs |
| `accent-amber-hover` | `#FFA83E` | `100%` (`1.00`) | `rgba(255, 168, 62, 1.00)` | Hover state for solid amber buttons |
| `accent-amber-press` | `#D9821E` | `100%` (`1.00`) | `rgba(217, 130, 30, 1.00)` | Pressed state for solid amber buttons |
| `accent-amber-tint` | `#F2992E` | `14%` (`0.14`) | `rgba(242, 153, 46, 0.14)` | Selected chain row background, `Modified` badge fill, EQ curve fill |
| `accent-amber-glow` | `#F2992E` | `28%` (`0.28`) | `rgba(242, 153, 46, 0.28)` | Subtle knob hover ring, active playhead halo |
| `signal-blue` | `#6B8BA4` | `100%` (`1.00`) | `rgba(107, 139, 164, 1.00)` | Secondary telemetry, compressor detector curve, Reference Match line |
| `signal-blue-tint` | `#6B8BA4` | `16%` (`0.16`) | `rgba(107, 139, 164, 0.16)` | Secondary scope fill under detector trace |
| `status-ok` | `#4E9F72` | `100%` (`1.00`) | `rgba(78, 159, 114, 1.00)` | Healthy SNR badge, clean room noise status, passed calibration step |
| `status-ok-tint` | `#4E9F72` | `16%` (`0.16`) | `rgba(78, 159, 114, 0.16)` | Passed step pill background in Calibration Modal |
| `status-warn` | `#D95B5B` | `100%` (`1.00`) | `rgba(217, 91, 91, 1.00)` | Clipping indicator (`> 0 dBTP`), fatal calibration error |
| `status-warn-tint` | `#D95B5B` | `18%` (`0.18`) | `rgba(217, 91, 91, 0.18)` | Clipping banner/warning pill fill |

---

## 3. Typography Scale

* **UI Font Family:** `Inter`, `Segoe UI`, or `SF Pro Display`
* **Numeric / Readout Font Family:** `JetBrains Mono`, `Roboto Mono`, or tabular-lining variant of UI font

| Role | Size | Weight | Line Height | Tracking | Case |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Brand Title** | `16 px` | Bold (`700`) | `20 px` | `-0.01em` | Title Case |
| **Modal Step Heading** | `20 px` | SemiBold (`600`) | `26 px` | `-0.01em` | Sentence Case |
| **Processor Title (Inspector)** | `18 px` | SemiBold (`600`) | `22 px` | `0` | Title Case |
| **Section / Card Header** | `12 px` | SemiBold (`600`) | `16 px` | `+0.04em` | Uppercase |
| **Group Label (`CLEANUP`, `SAFETY`)** | `10 px` | Bold (`700`) | `14 px` | `+0.08em` | Uppercase |
| **Body / Description** | `12 px` | Regular (`400`) | `18 px` | `0` | Sentence Case |
| **Button / Control Label** | `12 px` | Medium (`500`) | `16 px` | `0` | Title Case |
| **Micro-copy / Footer Hint** | `10.5 px` | Regular (`400`) | `14 px` | `0` | Sentence Case |
| **Meter Value / Knob Pill** | `12 px` | Medium (`500`) | `14 px` | `+0.01em` | Tabular Numeric |
| **Scope Axis Tick** | `9.5 px` | Regular (`400`) | `12 px` | `0` | Tabular Numeric |

---

## 4. Spacing, Grid & Corner Radii

### Spacing Scale (`4px` Base Unit)

| Token | Value | Usage |
| :--- | :--- | :--- |
| `space-1` | `4 px` | Icon-to-label gap, tight meter tick spacing |
| `space-2` | `8 px` | Control-to-control horizontal gap, list row gap |
| `space-3` | `12 px` | Standard card inner padding, inspector element gap |
| `space-4` | `16 px` | Major section/card vertical margin, modal padding |
| `space-6` | `24 px` | Knob grid column gap, modal hero spacing |

### Corner Radii

| Element | Radius | Border |
| :--- | :--- | :--- |
| **Outer Cards / Drawers / Modal** | `10 px` | `1px solid #2C323E` |
| **Sub-panels / Scopes / Waveforms** | `8 px` | `1px solid #2C323E` |
| **Buttons / Inputs / Dropdowns / Value Pills** | `6 px` | `1px solid #2C323E` (none on solid amber CTA) |
| **Badges / Quick-Switch Slots / EQ Band Chips** | `5 px` | `1px solid #2C323E` |
| **Toggle Switches / Meter Bars / LEDs / Nodes** | `999 px` (full pill/circle) | None (or `1.5px` ring on EQ nodes) |

---

## 5. Component Specifications & Dimensions

### Top Transport & Utility Shell
* **Row 1 (Primary Transport):** Height `48 px`, inner horizontal padding `16 px`. Contains Brand + Version, `Live`/`Muted` toggle pill (`28 px` height), `Calibrate` CTA (`30 px` height), `Recalibrate` button (`30 px` height), `Local Monitor` & `Live Bypass` toggles.
* **Row 2 (Routing & Preset Bar):** Height `38 px`, background `#15181E` or `#181B21`, bottom border `1px solid #2C323E`. Contains `Routing` pill, `Preset` dropdown + `Modified` badge, Quick-Switch Slots `1` & `2`, and compact utility links (`Signal Check`, `Shortcuts`, `Help`, `Reset`).

### Buttons & Toggles
* **Primary CTA (`Calibrate`, `Play`, `Done`):** Height `30 px` (`36 px` in modal), horizontal padding `14 px`, radius `6 px`.
  * Default: `#F2992E` fill, `#111317` text.
  * Hover: `#FFA83E` fill.
  * Pressed: `#D9821E` fill.
  * Disabled: `#262B35` fill, `#636B7A` (`60%` alpha) text.
* **Secondary Button (`Recalibrate`, `Load WAV`, `Save WAVs`):** Height `28 px–30 px`, horizontal padding `12 px`, `#1F232B` fill, `1px solid #2C323E` border, `#E6E8EC` text.
* **Segmented Switch (`Before | After`):** Height `28 px`, container `#111317`, `1px solid #2C323E`, inner padding `2 px`, active segment `#F2992E` with `#111317` text.
* **Toggle Switch:** Track `34 px × 18 px` (radius `999 px`), thumb `14 px × 14 px` circle.
  * Off: `#2C323E` track, `#9AA2B1` thumb.
  * On: `#F2992E` track, `#FFFFFF` thumb.

### Rotary Dials (Knobs)
* **Overall Bounding Box:** `64 px × 64 px` (dial cap `44 px` diameter, value arc radius `28 px`).
* **Arc Stroke Width:** `3.5 px`, rounded line caps, sweep from `225°` to `-45°` (`270°` total).
* **Track:** `#2C323E` | **Active Value Arc:** `#F2992E` | **Indicator Dot/Tick:** `4 px` circle in `#E6E8EC`.
* **Value Pill Below Dial:** `72 px × 24 px`, `#111317` fill, `1px solid #2C323E`, radius `6 px`, centered tabular text (`12 px`).
* **Interaction:** Vertical drag (`Ctrl`/`Shift` for fine), arrow keys when focused, double-click dial to reset, double-click pill to type exact value.

### Horizontal Sliders (`EQ`, `Reverb`)
* **Track Height:** `4 px`, `#2C323E`, radius `999 px`.
* **Fill:** `#F2992E`, radius `999 px`.
* **Thumb:** `14 px × 14 px` circle, `#E6E8EC` fill, `2px` border `#111317`.

### Meters & Scopes
* **Horizontal dBFS Bar Meters:** Track height `6 px`, `#111317` fill with `1px solid #2C323E`, radius `999 px`. Scale ticks at `-60, -30, -20, -10, 0 dBFS`.
* **Gain Reduction Meter:** Right-to-left or origin-from-0 bar, `#F2992E` fill.
* **Session Audition Waveform:** Min height `104 px`, segmented by `Room Noise` (4 s), `Normal Speech` (up to 30 s), `Loud Take` (5 s) with subtle vertical dividers (`1px solid #2C323E`) and `2 px` amber playhead.
* **Dynamics Scope:** Min height `76 px` (compact) to `140 px` (expanded). Dotted threshold lines in `#F2992E` (`70%` alpha) for Gate and `#6B8BA4` (`85%` alpha) for Compressor.

### Processing Chain Rail (Left Column)
* **Width:** `220 px` fixed (collapsible or scrollable on narrow widths).
* **Row Height:** `32 px`, radius `6 px`, horizontal padding `10 px`.
* **Enabled LED Dot:** `7 px × 7 px` circle — `#F2992E` when enabled, `#4A5160` when bypassed.
* **Selected Row State:** `#F2992E` (`14%` alpha) fill, `1px solid #5C4326` border, `#E6E8EC` text.
* **Execution Order Groups:**
  1. **CLEANUP:** `Input Trim`, `Gate`, `Denoise`
  2. **TONE & DYNAMICS:** `EQ`, `Dynamic EQ`, `Compressor`, `De-Esser`, `Gain Rider`
  3. **CREATIVE:** `Pitch` (tag `40 ms` latency when enabled), `Voice FX`, `Reverb`
  4. **SAFETY:** `Limiter` (always last)
  5. **SYSTEM:** `Global` (chain order & trim overview)

### Guided Calibration Modal
* **Max Width:** `740 px` | **Padding:** `24 px` | **Radius:** `12 px` | **Border:** `1px solid #2C323E`.
* **Stepper Tabs (3):** `1. Room Noise`, `2. Normal Speech`, `3. Loud Take (Optional)`.
  * Passed: `#4E9F72` (`16%` alpha) fill, `#4E9F72` text & checkmark.
  * Active: `#F2992E` (`14%` alpha) fill, `1px solid #F2992E` border, `#F2992E` text.
  * Pending: `#1F232B` fill, `#636B7A` text.
* **Actions Row:** Primary `Ready` / `Done (Finish Take)` / `Stop & Use`, secondary `Skip Take`, and post-speech management strip (`Retake Noise`, `Retake Speech`, `Capture Loud` / `Retake Loud`, `Skip Loud / Analyze`).

---

## 6. Reference Documents & Source Mapping

* `Source/PluginEditor.*` — Main console layout, LookAndFeel palette, rotary dials, EQ/Compressor graphs.
* `Source/ModuleOrder.h` & `Source/Pipeline.h` — Shared signal chain ordering, latency calculations (`46.3 ms` base + `40 ms` Pitch Correction), and creative FX routing.
* `Source/FactoryPresets.h` & `Source/PluginProcessor.cpp` — Unified factory/user preset pool, `Modified` dirty-state tracking, and 2-slot quick-switch bindings.
* `docs/ARCHITECTURE.md` — DSP chain, pop-free pre-open gate, STFT denoise, latency budget.
* `docs/CALIBRATION.md` — 3-take guided calibration flow, RAM-only lifetime rules, Reference Match.
* `docs/SESSIONS.md` — In-memory session concatenation, 15 ms crossfade A/B, Level Match, WAV export.
* `docs/sound-controls-and-presets-plan.md` — Unified preset pool and single `Sound controls` disclosure contract.
