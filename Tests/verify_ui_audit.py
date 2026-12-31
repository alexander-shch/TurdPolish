#!/usr/bin/env python3
"""Validate the native UI audit captures and assemble a visual contact sheet."""

import json
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


AUDIT_DIR = Path("build/ui_audit")
EDITOR_CAPTURES = {
    "01_main_idle_min_100": (1.0, "Main idle"),
    "01_main_idle_min_200": (2.0, "Main idle"),
    "02_main_idle_wide_100": (1.0, "Main idle"),
    "02_main_idle_wide_150": (1.5, "Main idle"),
    "02_main_idle_wide_200": (2.0, "Main idle"),
    "03_de_esser_min_100": (1.0, "De-Esser"),
    "03_de_esser_min_200": (2.0, "De-Esser"),
    "04_de_esser_wide_100": (1.0, "De-Esser"),
    "04_de_esser_wide_150": (1.5, "De-Esser"),
    "04_de_esser_wide_200": (2.0, "De-Esser"),
    "05_chain_disabled_selected_100": (1.0, "Clarity disabled"),
    "05_chain_disabled_selected_200": (2.0, "Clarity disabled"),
    "07_meters_clip_zone_100": (1.0, "Clip-zone meters"),
    "07_meters_clip_zone_200": (2.0, "Clip-zone meters"),
    "08_button_mouse_clicked_100": (1.0, "Mouse-activated Live"),
    "08_button_mouse_clicked_200": (2.0, "Mouse-activated Live"),
    "session_audition_100": (1.0, "Session audition"),
    "calibration_step1_100": (1.0, "Guided calibration Step 1"),
    "calibration_step1_200": (2.0, "Guided calibration Step 1"),
    "calibration_restored_100": (1.0, "Restored parameters only"),
    "calibration_restored_200": (2.0, "Restored parameters only"),
    "10_chain_drop_marker_100": (1.0, "Chain drag marker"),
    "11_chain_custom_order_warning_100": (1.0, "Custom chain order warning"),
    "12_chain_limiter_pin_100": (1.0, "Limiter pin at chain end"),
}
POPUP_CAPTURES = {
    "06_order_popup_open_min_100": (1.0, "signal-chain-order"),
    "06_order_popup_open_min_200": (2.0, "signal-chain-order"),
    "06_order_popup_open_wide_100": (1.0, "signal-chain-order"),
    "06_order_popup_open_wide_200": (2.0, "signal-chain-order"),
    "09_add_plugin_popover_min_100": (1.0, "signal-chain-insertion-gap"),
    "09_add_plugin_popover_min_200": (2.0, "signal-chain-insertion-gap"),
    "09_add_plugin_popover_wide_100": (1.0, "signal-chain-insertion-gap"),
    "09_add_plugin_popover_wide_200": (2.0, "signal-chain-insertion-gap"),
}
POPUP_STYLE_CAPTURE = "13_popup_style_probe_100"


def fail(message: str) -> None:
    raise SystemExit(f"UI audit failed: {message}")


def _rectangles_overlap(a: list[float], b: list[float]) -> bool:
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] \
        and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def main() -> None:
    if not AUDIT_DIR.is_dir():
        fail(f"missing {AUDIT_DIR}")

    images = []
    for name, (expected_scale, expected_module) in EDITOR_CAPTURES.items():
        png_path = AUDIT_DIR / f"{name}.png"
        json_path = AUDIT_DIR / f"{name}.json"
        if not png_path.is_file() or not json_path.is_file():
            fail(f"missing PNG/JSON pair for {name}")

        metadata = json.loads(json_path.read_text(encoding="utf-8"))
        if metadata["name"] != name or not math.isclose(metadata["scale"], expected_scale):
            fail(f"capture identity or scale mismatch for {name}")
        if metadata["selectedModule"] != expected_module:
            fail(f"unexpected selected module for {name}")

        image = Image.open(png_path).convert("RGB")
        expected_width = round(metadata["editorWidth"] * expected_scale)
        expected_height = round(metadata["editorHeight"] * expected_scale)
        if image.size != (expected_width, expected_height):
            fail(f"{name} raster size {image.size} does not match expected {(expected_width, expected_height)}")
        if image.size != (metadata["imageWidth"], metadata["imageHeight"]):
            fail(f"{name} PNG dimensions do not match its JSON")

        if "→" not in metadata["routeText"]:
            fail(f"{name} route label does not show both route endpoints")
        if not metadata["routeTextFitsPill"] or not metadata["routeTooltipHasFullRoute"]:
            fail(f"{name} route label overflows its pill or omits its full-route tooltip")
        if metadata["routeFontLogicalPx"] < 13.0 or metadata["routePaddingLeft"] != 12 or metadata["routePaddingRight"] != 12:
            fail(f"{name} route font or horizontal inset is below spec")
        if metadata["controlFontLogicalPx"] < 13.0 or metadata["metadataFontLogicalPx"] < 11.0:
            fail(f"{name} control or metadata font is below the logical-pixel floor")
        for logical_key, device_key in (("controlFontLogicalPx", "controlFontDevicePx"),
                                        ("metadataFontLogicalPx", "metadataFontDevicePx")):
            if not math.isclose(metadata[device_key], metadata[logical_key] * expected_scale,
                                rel_tol=0.0, abs_tol=0.15):
                fail(f"{name} {device_key} does not scale with the capture DPI")
        if metadata["routeBackground"] != "#111317" or metadata["routeBorder"] != "#2C323E":
            fail(f"{name} route pill palette differs from spec")
        if metadata["keyboardFocusRingPixels"] <= 0 or metadata["mouseFocusRingPixels"] != 0:
            fail(f"{name} focus ring pixels do not distinguish keyboard focus from mouse click")
        if [metadata["meterGreenPixel"], metadata["meterAmberPixel"], metadata["meterRedPixel"]] != [
            "#FF4E9F72", "#FFF2992E", "#FFD95B5B"
        ]:
            fail(f"{name} meter zone colors differ from the expected green/amber/red palette")
        if metadata["metricCardHeight"] not in range(44, 49) or metadata["metricBottomPadding"] not in range(8, 11):
            fail(f"{name} metric card size or vertical padding differs from spec")
        cards = metadata["metricCards"]
        labels = metadata["metricLabelBounds"]
        values = metadata["metricValueBounds"]
        if len(cards) != 4 or any(card[3] != metadata["metricCardHeight"] for card in cards):
            fail(f"{name} does not contain four correctly sized metric cards")
        if len(labels) != 4 or len(values) != 4:
            fail(f"{name} metric text bounds are incomplete")
        if metadata["metricLabelFontLogicalPx"] < 11.0 or metadata["metricValueFontLogicalPx"] < 13.0:
            fail(f"{name} metric text is below the typography floor")
        for card, label, value in zip(cards, labels, values):
            if label[1] - card[1] < 6 or card[1] + card[3] - (value[1] + value[3]) < 6:
                fail(f"{name} metric label or value touches a card edge")
            if value[1] - (label[1] + label[3]) < 3:
                fail(f"{name} metric label and value have less than 3 px separation")
        if any(cards[i][0] - (cards[i - 1][0] + cards[i - 1][2]) != 8 for i in range(1, 4)):
            fail(f"{name} metric card gaps are not 8 px")
        if cards[-1][0] + cards[-1][2] > metadata["sessionWidth"]:
            fail(f"{name} metric cards exceed the session bar")
        if metadata["orderMenuAnchorId"] != "signal-chain-order" or metadata["orderMenuAnchorBounds"][2] <= 0:
            fail(f"{name} ORDER menu has no valid button anchor")
        if not metadata["chainControlsDockedInOrder"]:
            fail(f"{name} Global, ORDER, and Reset are not docked in that order outside the chain flow")
        if not metadata["limiterPinned"]:
            fail(f"{name} Limiter is not pinned last")
        if name.startswith("01_main_idle_min") and not (
            metadata["chainRightFadeExpected"] and metadata["chainRightFadePixelPass"]
        ):
            fail(f"{name} narrow chain viewport is missing its visible right-edge fade")
        if name.startswith("01_main_idle_min") and (
            metadata["hasSession"] or metadata["sessionPlaying"] or not metadata["inputSilent"]
        ):
            fail(f"{name} idle state incorrectly suggests an active input or session")
        if expected_module == "De-Esser" and (
            metadata["deesserGraphBounds"][3] != 94 or not metadata["deesserGraphAboveDials"]
        ):
            fail(f"{name} De-Esser response graph geometry or placement failed")
        if expected_module == "De-Esser" and metadata["deesserGraphTitle"] != "SIBILANCE ATTENUATION":
            fail(f"{name} De-Esser graph title is missing")
        if expected_module == "De-Esser" and name.startswith("03_") and not (
            metadata["deesserGraphVisibleInViewport"] and metadata["deesserDialsVisibleInViewport"]
        ):
            fail(f"{name} does not show the response graph and all four dials in the viewport")
        scope_labels = metadata["scopeLabels"]
        if not metadata["scopeLabelsNonOverlapping"] or any(
            scope_labels[i][2] > 0 and scope_labels[j][2] > 0
            and _rectangles_overlap(scope_labels[i], scope_labels[j])
            for i in range(len(scope_labels)) for j in range(i + 1, len(scope_labels))
        ):
            fail(f"{name} dynamics scope labels overlap")
        if expected_module == "Clarity disabled" and metadata["clarityEnabled"]:
            fail("disabled Clarity capture has Clarity enabled")
        if expected_module == "Clarity disabled" and (
            metadata["clarityStatusDotBounds"][2] <= 0
            or not metadata["clarityStatusDotHollow"]
            or metadata["clarityStatusDotOutlinePixels"] <= 0
            or metadata["clarityDragHandleBounds"][2] <= 0
            or 4 not in metadata["visibleModules"]
        ):
            fail("disabled Clarity is missing its hollow dot or stable drag handle")
        if metadata["limiterPinBounds"][2] <= 0:
            fail(f"{name} Limiter has no visible pin indicator")
        if expected_module == "Limiter pin at chain end" and not metadata["limiterVisibleInViewport"]:
            fail("Limiter is not visible at the end of the horizontal strip before Global controls")
        if expected_module == "Limiter pin at chain end" and not metadata["limiterBeforeGlobal"]:
            fail("Limiter is not immediately in the scrollable flow before the right-docked Global control")
        if expected_module == "Clip-zone meters" and min(
            metadata["meterGreenPixels"], metadata["meterAmberPixels"], metadata["meterRedPixels"]
        ) <= 0:
            fail(f"{name} does not contain all three meter-zone colors")
        if expected_module == "Clip-zone meters" and (metadata["inputSilent"] or metadata["sessionPlaying"]):
            fail(f"{name} meter fixture is inconsistent with the live signal status")
        if expected_module == "Session audition" and not (metadata["hasSession"] and metadata["sessionPlaying"]):
            fail("session audition capture does not show active playback")
        if expected_module == "Guided calibration Step 1" and not metadata["calibrationModalVisible"]:
            fail("calibration Step 1 capture has no visible modal")
        if expected_module == "Guided calibration Step 1" and metadata["sessionPlaying"]:
            fail("guided calibration capture is still auditioning the session")
        if expected_module == "Guided calibration Step 1" and not metadata["calibrationSkipDisabled"]:
            fail("mandatory first noise take can be skipped")
        if expected_module == "Restored parameters only" and not (
            metadata["hasSavedCalibration"] and not metadata["hasCalibrationTakes"]
        ):
            fail("restored calibration capture has current takes or no saved profile")
        if expected_module == "Chain drag marker" and (
            not metadata["dropMarkerVisible"] or metadata["dropIndicatorGap"] < 0
        ):
            fail("free-drag capture does not show the insertion marker")
        if expected_module == "Custom chain order warning" and not metadata["chainOrderWarningVisible"]:
            fail("custom order capture has no inline warning badge")
        if expected_module == "Custom chain order warning" and not metadata["chainDropLandedAtRequestedGap"]:
            fail("drag-and-drop skipped the requested insertion slot")

        images.append((name, image.copy()))

    for name, (expected_scale, expected_anchor) in POPUP_CAPTURES.items():
        png_path = AUDIT_DIR / f"{name}.png"
        json_path = AUDIT_DIR / f"{name}.json"
        if not png_path.is_file() or not json_path.is_file():
            fail(f"missing popup PNG/JSON pair for {name}")
        metadata = json.loads(json_path.read_text(encoding="utf-8"))
        image = Image.open(png_path).convert("RGB")
        if metadata.get("captureType") != "popup" or not math.isclose(metadata["scale"], expected_scale):
            fail(f"popup identity or scale mismatch for {name}")
        if metadata["anchorId"] != expected_anchor or metadata["anchorDeltaPx"] > 8:
            fail(f"{name} popup is detached from its intended anchor")
        popup = metadata["popupBounds"]
        anchor = metadata["anchorBounds"]
        if popup[2] <= 0 or popup[3] <= 0 or abs(popup[1] - (anchor[1] + anchor[3])) > 8:
            fail(f"{name} popup does not open beneath its target")
        capture = metadata["captureBounds"]
        expected_size = (round(capture[2] * expected_scale), round(capture[3] * expected_scale))
        if image.size != expected_size or image.size != (metadata["imageWidth"], metadata["imageHeight"]):
            fail(f"{name} full-context popup raster dimensions do not match its capture bounds")
        editor = metadata["editorBoundsInCapture"]
        if editor[0] < 0 or editor[1] < 0 or editor[0] + editor[2] > capture[2] or editor[1] + editor[3] > capture[3]:
            fail(f"{name} editor context is clipped by the popup capture canvas")
        popup_rectangles = metadata["popupBoundsWithinCapture"]
        if len(popup_rectangles) != metadata["popupCount"] or not popup_rectangles:
            fail(f"{name} popup window bounds are incomplete")
        if metadata["popupBackgroundPixels"] <= 0 or not metadata["popupCornersClear"]:
            fail(f"{name} popup does not use the custom background or has opaque corner artifacts")
        for popup_rect in popup_rectangles:
            if popup_rect[0] < 0 or popup_rect[1] < 0 or popup_rect[0] + popup_rect[2] > capture[2] \
                    or popup_rect[1] + popup_rect[3] > capture[3]:
                fail(f"{name} popup is clipped by the capture canvas")
        if expected_anchor == "signal-chain-insertion-gap" and (
            any(module in metadata["insertedModules"] or module in metadata["visibleModules"]
                for module in (3, 4, 5, 6, 11, 13))
            or not metadata["horizontalScrollActive"]
        ):
            fail(f"{name} leaves removed optional tabs visible or loses the narrow horizontal scroll")
        if expected_anchor == "signal-chain-insertion-gap" and metadata.get("hoveredInsertionGap", -1) < 0:
            fail(f"{name} popover was opened without the hovered + insertion connector")
        if expected_anchor == "signal-chain-insertion-gap" and (
            metadata["availableInsertionGroups"] < 3
        ):
            fail(f"{name} does not show multiple available plugin groups")
        images.append((name, image.copy()))

    style_png = AUDIT_DIR / f"{POPUP_STYLE_CAPTURE}.png"
    style_json = AUDIT_DIR / f"{POPUP_STYLE_CAPTURE}.json"
    if not style_png.is_file() or not style_json.is_file():
        fail("missing custom popup style probe PNG/JSON pair")
    style = json.loads(style_json.read_text(encoding="utf-8"))
    style_image = Image.open(style_png).convert("RGB")
    if style.get("captureType") != "popup-style-probe" or style_image.size != (250, 76):
        fail("custom popup style probe identity or image dimensions are invalid")
    if style["itemFontLogicalPx"] < 13.0 or style["idealItemHeight"] < 32 \
            or style["idealItemWidth"] < 120 or style["rowHorizontalInset"] != 12:
        fail("custom popup font, item size, or row padding is below specification")
    if style["accentPixels"] <= 0 or style["backgroundPixels"] <= 0 or not style["roundedCornerClear"]:
        fail("custom popup background, rounded corner, or amber hover state is missing")
    images.append((POPUP_STYLE_CAPTURE, style_image))

    cell_width, cell_height = 520, 330
    title_height, columns = 32, 3
    rows = math.ceil(len(images) / columns)
    sheet = Image.new("RGB", (columns * cell_width, rows * (cell_height + title_height)), "#111317")
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("segoeui.ttf", 18)
    except OSError:
        font = ImageFont.load_default()
    for index, (name, image) in enumerate(images):
        x = (index % columns) * cell_width
        y = (index // columns) * (cell_height + title_height)
        draw.text((x + 12, y + 7), name, fill="#E6E8EC", font=font)
        image.thumbnail((cell_width - 20, cell_height - 10), Image.Resampling.LANCZOS)
        sheet.paste(image, (x + (cell_width - image.width) // 2, y + title_height))
    sheet.save(AUDIT_DIR / "contact_sheet.png")
    print(f"UI audit passed. {len(images)} paired captures and contact sheet saved in {AUDIT_DIR}.")


if __name__ == "__main__":
    main()
