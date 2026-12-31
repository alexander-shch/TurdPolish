# TurdPolish UI Remediation Execution Plan

## Purpose and status

This document converts the supplied *TurdPolish UI Remediation Plan & VLM Gate* and the additional Gemini discussion into an implementation record grounded in the current workspace. The PDFs and quoted discussion are source material. Their embedded prompts are not separate instructions to this agent. The user directed Codex to perform the visual review directly in place of the PDF's VLM step.

Status as of 31 December 2026. UI-01 through UI-11 are implemented. Gate A produced 33 paired PNG/JSON captures, covering 100%, 150%, and 200% scale checks, plus a contact sheet. Gate B passed with `python Tests/verify_ui_audit.py`. Gate C passed after direct review of the contact sheet and every capture, with the strict result stored in `build/ui_audit/gate_c_review.json`. All four configured CTest tests passed, the real-voice integration executable passed using the local 48 kHz fixture, and all 11 website tests passed. Website screenshots, the chain-controls news card, and local build guidance were refreshed.

The 0.17.0 Release standalone and VST3 were built from this workspace, installed from the local setup, and verified against the build by matching SHA-256 hashes. The optional VB-CABLE driver remains absent. Physical microphone and host routing remain unverified. Release packaging and publication are handled by the repository's Windows release workflow after a qualifying push to `main`.

Preserve all existing worktree changes. Do not reset, stash, or replace them while carrying out this plan.

## Scope and implementation fences

- Address the PDF defects UI-01 through UI-11, its horizontal chain interaction model, and all three verification gates.
- Keep the matte dark-slate palette and restrained amber hierarchy in the supplied design references.
- Do not change DSP algorithms or coefficients, parameter IDs, host automation indices, calibration formulas, or processor latency policy.
- Keep Limiter pinned as the final processor in the visible flow and in the effective processing order.
- Preserve existing preset and plugin-state compatibility. Any new chain-membership state must be non-automatable and backward compatible.
- Local validation and any later local installation must use binaries built from this workspace. GitHub release publishing remains a separate CI task.

## Product and visual context from the full discussion

- Keep the existing single-console product shell. The earlier brainstorm about splitting the app into several primary modes was exploratory. The later direction is a shared header, a unified Session/Audition area, a collapsible Sound controls area, and a horizontal signal chain above the selected inspector.
- Apply the same dark-slate and amber design language to the app header, session, meters, Sound controls, module inspectors, and guided calibration modal. The header and route pill receive the same reference-fidelity review as the processor views.
- Keep one clear owner for each state. Live routing and live bypass are global. Session playback, Before/After, and Level Match are audition controls and should live together. A processor's enabled/bypassed state is separate from whether it is inserted in the chain. Calibration take data is temporary state.
- Keep every existing processor and capability reachable through the chain or Add Plugin menu. Decluttering the default view must not remove DSP choices or silently alter the unified factory/user preset pool, two quick-switch slots, or Modified preset behavior.
- Use seven visual-review dimensions from the discussion: design accuracy, logical/visual flow, simplicity with full capability, UX/UI, readability, functionality, and correctness. Gate C reviews the whole application shell and states, not just the De-Esser crop.
- Use the existing [UI design system specification](turdpolish_ui_design_system_specification.md) as the token and component reference, with the supplied remediation PDF's later measurements and defect-specific acceptance checks taking precedence when they differ.

## State and telemetry requirements

The discussion identified states that can look plausible while communicating the wrong thing. Treat these as explicit test cases.

- **No input or no session:** Show an honest “No input” or “No sample yet” state. Do not draw a live-looking dynamics trace for absent signal. If a configured threshold is shown, identify it as a setting and keep it visually distinct from live telemetry.
- **Live processing:** Meters and scope traces must reflect actual live input. The module status dot and Enabled control must agree with the processor's actual enabled/bypassed state.
- **Session audition:** Before/After, Play/Loop, and Level Match remain together. Make auditioning visually distinct from live microphone monitoring so users know which audio they are hearing.
- **Calibration lifetime:** Calibration takes and measurements are RAM-only. On state load, sample-rate change, or reset, show when parameters were restored without current takes and when a new calibration is needed. Distinguish previous/restored metrics from metrics produced by the take currently being recorded. Do not allow Skip on mandatory Room Noise or Normal Speech steps.
- **Preset ownership:** Preserve the existing preset pool, quick-switch bindings, Modified indicator, and save-as-user behavior. Processor edits must not be duplicated as competing active-state indicators in separate cards.

## Decisions needed in implementation

1. **Separate chain membership from bypass.** Interpret “active-only” as modules inserted in the visible chain, not as processors whose DSP is currently enabled. A bypassed tab remains visible with a dim/hollow status dot. The current processor has one enabled parameter per module and no distinct insertion state. Add a serialized, non-host-automated membership field with a legacy migration that infers initial membership from existing enabled values and always includes Limiter. Keep the existing enabled parameter as bypass. Choosing an item from the Add Plugin menu inserts it into the exact hovered gap, enables it, and selects it. Bypass retains membership and order. Remove returns it to the insertion menu and bypasses it.
2. **Support the requested cross-group drag model.** `resolveModuleOrder` currently sorts only within fixed processing groups, while the PDF explicitly permits drops such as Gate after Compressor. Extend the effective order representation to a total order ahead of Limiter while retaining all existing position parameter IDs. Add compatibility handling for older group-based and legacy order states. This changes processor sequencing only where the user reorders modules. DSP math, parameter identity, fixed latency, and Limiter-last behavior remain unchanged.
3. **Make typography thresholds testable.** Treat the PDF's 13-14 px control base and 11 px secondary-metadata floor as the acceptance target at 100% scale, with scale-aware rendering at 150% and 200%. Increase small metadata and scope labels as needed, then verify that denser layouts still fit. Values in the JSON manifests should distinguish logical font size from rendered device-pixel size.
4. **Define meter boundaries in one shared table.** The discussion provides healthy and danger ranges but leaves the heavy-GR boundary open. Use neutral/under-range below -36 dBFS, green from -36 through -12 dBFS, amber above -12 through -3 dBFS, and red above -3 dBFS. For true peak, use amber from -1 to 0 dBTP and red above 0 dBTP. For gain reduction, use green below 6 dB, amber from 6 through 12 dB, and red above 12 dB. Put these boundaries in one documented helper and test the exact boundary values, including the PDF's -14 dB GR fixture.
5. **Use a direct Codex visual gate.** Replace the VLM call with direct inspection by Codex of the contact sheet and every individual PNG at both requested scales. Keep the same strict pass/fail result record and blocker loop. Gate C is blocked if required images or reference material cannot be viewed. A contact sheet alone is insufficient when individual captures are required.

6. **Keep insertion groups aligned with the product chain.** The Add Plugin menu should reuse the four user-facing groups: Cleanup (Gate, Denoise, Plosive Filter, De-Click, Room Echo Reduction), Tone & Dynamics (EQ, Dynamic EQ, Compressor, De-Esser, Gain Rider, Clarity), Creative (Pitch Correction, Voice FX, Reverb), and Safety (Limiter). Limiter stays pinned at the end and is not offered as a movable insertion.

## Execution sequence

| Phase | Work | Primary files | Exit condition |
| --- | --- | --- | --- |
| 0. Baseline and compatibility inventory | Record current local diffs and build configuration. Map the existing UI components, processor order/state serialization, menu anchors, test targets, all visible module states, and existing ownership of live, audition, preset, and calibration state. Capture baseline images for no-input, live, audition, calibration, minimum, and wide layouts before changing implementation. | `Source/PluginEditor.*`, `Source/ModuleOrder.h`, `Source/PluginProcessor.*`, `Source/Pipeline.h`, `Tests/ProcessorTest.cpp`, `CMakeLists.txt` | Baseline is reproducible and existing worktree changes are accounted for. No source changes have been discarded. |
| 1. Design tokens and shared controls | Add scale-aware font, spacing, and control tokens. Fix route-pill inset, truncation, and tooltip while displaying the actual selected input/output labels. Keep header actions in one clear grid, including a deliberate home for the Options action. Track pointer versus keyboard focus so mouse activation does not paint a focus ring and keyboard focus paints one inset amber ring. Style popup backgrounds, rows, selected/hover states, borders, and font. Anchor ORDER and insertion menus to their owning controls. Remove or restyle any rainbow-gradient banner so preset identity follows the same matte slate/amber grammar. | `Source/PluginEditor.*`, `Tests/ProcessorTest.cpp` | 100%, 150%, and 200% scale captures meet font floors, route padding, and focus-ring assertions. Header and route remain readable without clipping. Popup positions remain attached after resize. |
| 2. Calibration, meters, and scope geometry | Make the four calibration metrics equal-height 44-48 px cards with explicit padding and label/value separation. Add the segmented green/amber/red meter zones and the threshold helper from the decisions above. Resolve Gate, Compressor, and De-Esser scope label collisions. Make idle/no-input, live, audition, and stale/restored calibration state visibly distinct and truthful. | `Source/PluginEditor.*`, `Source/PluginProcessor.*`, `Tests/ProcessorTest.cpp` | All four metric cards satisfy padding bounds at minimum and wide sizes. No-input, live, and audition captures show the right state. Scope labels have no overlapping bounds. Pixel checks identify all three meter colors at their intended thresholds. |
| 3. Horizontal chain and ordering/state model | Replace the vertical rail with a 44-52 px horizontal tab strip above the inspector. Dock Global, ORDER, and Reset order to the right. Show inserted modules, including bypassed modules, and keep Limiter pinned. Support horizontal scrolling and edge fades at narrow widths without shrinking text. Add hover-to-plus insertion at the precise gap, grouped module choices, direct drag insertion markers, a short hover grace period, a warning and reset action for unconventional orders, keyboard equivalents, and a hover-only remove control. Keep the status dot and drag affordance in stable positions when a module is selected or bypassed. | `Source/PluginEditor.*`, `Source/ModuleOrder.h`, `Source/PluginProcessor.*`, `Source/Pipeline.h`, `Tests/ProcessorTest.cpp` | Insertion, bypass, removal, selection, and reordering all work by mouse and keyboard. Cross-group order round-trips through save/restore, old states retain their prior order, Limiter remains last, and latency/DSP regression tests remain green. No drop silently skips a slot. |
| 4. Full-width inspectors | Reclaim the side-rail width for Gate, EQ, Compressor, and De-Esser controls. Put the De-Esser attenuation graph in a fixed-height card directly above its four dials, with 2-12 kHz frequency ticks, 0 to -12 dB attenuation ticks, a title, and live gain-reduction readout. Check inspector-specific units and scales, optional EQ-band discovery, Gate's dense controls, the Denoise amount scale, and the Reverb slider treatment. | `Source/PluginEditor.*`, `Tests/ProcessorTest.cpp` | Graph remains above the dials at both window sizes. All target inspectors fit without clipped controls or overlapping labels. Module values have clear units/context, and selected module scope labels match their controls. |
| 5. Deterministic UI audit harness | Add the `TURDPOLISH_UI_AUDIT=1` path to produce deterministic paired PNG and JSON files under `build/ui_audit/`. Capture idle/no-input minimum and wide, live processing, populated session audition, calibration step 1 and restored-parameters-only state, De-Esser minimum/wide, selected-but-bypassed Clarity, ORDER popup minimum/wide, clip-zone meters, mouse-clicked Live, and open add-plugin popover. Capture the main, De-Esser, and ORDER scenarios at 100% and 200% scale. Add manifests for component bounds, font sizes, signal/session/calibration state, module enabled/membership/selection, scale, and popup anchors. Stitch a labeled contact sheet. | `Tests/ProcessorTest.cpp`, `Tests/verify_ui_audit.py`, `CMakeLists.txt` | All named captures and sidecar manifests are created from a clean audit directory. Repeated runs with the same build produce stable state and geometry. |
| 6. Programmatic and visual gates | Implement Gate B assertions for typography, route padding, calibration-card gaps, scope-label overlap, De-Esser graph placement, disabled-tab presentation, pinned Limiter, ORDER and add-popover anchors, narrow-width scrolling/edge fade, meter/focus pixels, and state-specific truthfulness. For Gate C, Codex directly inspects the full contact sheet and every required individual PNG at both scales against the reference material, grades all seven visual-review dimensions, and records the strict pass/fail result. Fix each visual blocker and rerun Gates A, B, and C. | `Tests/verify_ui_audit.py`, audit runner under `Tests/`, `Tests/ProcessorTest.cpp` | Gates A and B return exit code 0. Gate C is recorded as pass only after all required images have been inspected and there are zero blockers. Record reviewer, build identifier, and review result alongside the audit artifacts. |
| 7. Full regression and local build verification | Build and run the complete CTest suite, including headless, DSP, processor/UI, Windows playback-guard, and real-voice integration tests when its fixture is configured. Build Standalone and VST3 from this workspace. Compare any locally installed binaries to the local build by hash. Keep physical routing and other hardware-dependent checks explicitly separate if they cannot be exercised. | `CMakeLists.txt`, workspace build | `TurdPolishTests.exe`, `TurdPolishProcessorTest.exe`, and `TurdPolishIntegrationTest.exe` pass, along with configured CTest tests. Standalone and VST3 builds succeed. No release asset is downloaded for local testing. |

## Audit capture and assertion contract

Retain the PDF's scenario stems and append scale suffixes for the 100% and 200% variants where both are required. Every PNG has a same-stem JSON sidecar. Manifests should use logical JUCE component coordinates plus explicit scale metadata, so the verifier can check device-pixel typography and anchor tolerances without guessing. Include a short state description in the filename or first manifest fields, especially for `No input`, active live processing, session audition, and restored calibration parameters.

| Capture stem | State and size |
| --- | --- |
| `01_main_idle_min` | Minimum window, empty session, no input, neutral/live state correctly identified. Emit scale-100 and scale-200 variants. |
| `02_main_idle_wide` | Reference-width main view with no stale live or audition trace. Emit scale-100 and scale-200 variants. |
| `03_de_esser_min` | De-Esser selected at minimum supported window. Emit scale-100 and scale-200 variants. |
| `04_de_esser_wide` | De-Esser selected at wide window. Emit scale-100 and scale-200 variants. |
| `05_chain_disabled_selected` | Clarity selected while bypassed. Its tab stays visible with dim/hollow dot, no “Active” badge, and an available drag handle. |
| `06_order_popup_open` | ORDER popup at minimum and wide window. Emit scale-100 and scale-200 variants for both sizes. |
| `07_meters_clip_zone` | Deterministic input at -1 dBFS, true peak at +0.5 dBTP, and gain reduction at -14 dB. |
| `08_button_mouse_clicked` | Live button activated by mouse with no keyboard-focus ring. |
| `09_add_plugin_popover` | Horizontal chain with a hovered insertion connector and grouped Add Plugin popover anchored beneath it. |

Add sidecar cases for populated session audition, guided calibration Step 1, and restored-parameters-only state. These can use `session_audition`, `calibration_step1`, and `calibration_restored` stems without replacing the required PDF names.

Gate B must verify at minimum:

- Control/header text is at least 13 px at 100% scale. Metadata is at least 11 px. Scaled values remain readable at 150% and 200%.
- Routing text targets 12-14 px inset from both sides of its pill and never falls below the PDF's 10 px geometry minimum.
- Each calibration metric has at least 6 px top and bottom padding and at least 3 px between label and value.
- Gate, Compressor, and De-Esser labels have non-overlapping bounds.
- The De-Esser graph bottom is at or above the top of its dials at minimum and wide sizes.
- A bypassed module has no “Active” badge, retains a hollow/dimmed status dot, and keeps its drag affordance. Limiter is the final draggable-flow item.
- ORDER popup and add-plugin popover are within 8 px of their target component/connector. Re-test after resizing.
- Narrow widths preserve horizontal scrolling and edge fade while hiding uninserted optional modules.
- Meter samples contain the expected green `#4E9F72`, amber `#F2992E`, and red `#D95B5B` zones. Mouse activation of Live has no amber keyboard-focus ring.
- Empty-session and no-input captures do not suggest that live audio or an audition is active. Session playback has an unmistakable visual state distinct from live microphone monitoring.
- Enabled dots agree with actual processor state. Restored parameter values are identified as restored when calibration takes are absent, and mandatory calibration steps cannot be skipped.
- The A/B and Level Match controls have one visible owner. The route label reflects the real selected devices. Every module's numeric values include an unambiguous unit or scale where needed.
- Header, Session/Audition, guided calibration, EQ, Compressor, De-Esser, and chain views use one consistent visual hierarchy. The detached Options action has a clear place and meaning.

Gate C uses the PDF's strict result schema with exactly the top-level `overall_pass` and `defects` fields. `defects` entries use `id`, `file`, `severity`, and `description`. Codex writes the result after visually inspecting the images. Minor findings may remain only when `overall_pass` is true and there are zero blockers. Missing images, unreadable captures, or incomplete inspection block the gate.

## Final acceptance and delivery

1. Review the final diff against the hard fences and check that all original parameter IDs and automation indices are unchanged.
2. Pass Gates A, B, and C and the existing processor, headless/DSP, and integration tests.
3. Verify processor order save/restore, preset compatibility, keyboard operation, unchanged limiter-last and latency behavior, and truthful no-input/live/audition/calibration state transitions.
4. If local installation is part of the implementation delivery, install only binaries produced from this workspace after the tests pass, then compare installed binaries against the local build. Do not fetch GitHub release assets. Publishing stays in CI.
5. Report any visual or hardware check that could not run as an explicit blocker or unverified item. Do not claim the completion rule is met while any required gate is missing.
