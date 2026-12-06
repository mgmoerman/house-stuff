#!/usr/bin/env python3
"""Generate LVGL backgrounds for lighting, heat-pump and history pages."""

from pathlib import Path
from statistics import median
from PIL import Image, ImageDraw

import dashboard_layout as layout

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT.parent / "esp32-wall-panel-mockups" / "warm-natural-portrait"
PAGES = {
    "lighting": "02-lighting-320x480.png",
    "heatPumps": "03-heat-pumps-320x480.png",
    "heatHistory": "04-heat-pump-history-320x480.png",
    "settings": "05-settings-320x480.png",
}
OUT_H = ROOT / "include" / "SecondaryMockupAssets.h"
OUT_CPP = ROOT / "src" / "SecondaryMockupAssets.cpp"
PREVIEW = ROOT / "assets" / "page-templates"


def blank(image, box, card_x, expected):
    reference = image.copy()
    left, top, right, bottom = box
    colors = []
    for y in range(top, bottom + 1):
        candidates = [reference.getpixel((x, y)) for x in range(card_x[0], card_x[1] + 1)]
        row = [p for p in candidates if sum((p[c] - expected[c]) ** 2 for c in range(3)) < 75 ** 2]
        if not row:
            row = [expected]
        colors.append(tuple(round(median(p[c] for p in row)) for c in range(3)))
    for i, y in enumerate(range(top, bottom + 1)):
        neighbors = colors[max(0, i - 4):min(len(colors), i + 5)]
        color = tuple(round(sum(p[c] for p in neighbors) / len(neighbors)) for c in range(3))
        for x in range(left, right + 1):
            image.putpixel((x, y), color)


def horizontal_blend(image, box, left_sample, right_sample):
    """Remove header content while retaining its left-to-right color falloff."""
    left, top, right, bottom = box
    reference = image.copy()
    for y in range(top, bottom + 1):
        a = reference.getpixel((left_sample, y))
        b = reference.getpixel((right_sample, y))
        for x in range(left, right + 1):
            ratio = (x - left) / max(1, right - left)
            image.putpixel((x, y), tuple(round(a[c] * (1 - ratio) + b[c] * ratio)
                                         for c in range(3)))


images = {}
for name, filename in PAGES.items():
    images[name] = Image.open(SOURCE / filename).convert("RGB").resize((320, 480), Image.Resampling.LANCZOS)

# Header values.
# Clear the complete mock clock, including the leading digits.  The Wi-Fi icon
# has its own patch so both can be redrawn independently at runtime.
blank(images["lighting"], (205, 5, 279, 39), (5, 314), (43, 19, 12))
blank(images["lighting"], (282, 5, 314, 39), (5, 314), (43, 19, 12))
blank(images["heatPumps"], (15, 5, 102, 39), (5, 314), (43, 19, 12))
blank(images["heatPumps"], (278, 5, 314, 39), (5, 314), (43, 19, 12))
blank(images["heatHistory"], (250, 7, 313, 42), (5, 314), (43, 19, 12))
horizontal_blend(images["settings"], (220, 5, 314, 42), 216, 318)

# Remove the differing baked-in navigation headers. LVGL draws one shared
# title/time/Wi-Fi layout over all three secondary top-level pages.
horizontal_blend(images["lighting"], (12, 5, 202, 44), 7, 204)
horizontal_blend(images["heatPumps"], (12, 5, 272, 44), 7, 275)
horizontal_blend(images["settings"], (12, 5, 205, 44), 7, 210)

# LVGL renders one consistent four-position indicator on every main page.
for name in ("lighting", "heatPumps", "settings"):
    blank(images[name], (115, 448, 205, 477), (5, 314), (43, 19, 12))

# Heat-pump page: remove all example states, measurements and spark lines.
olive, sand = (76, 80, 45), (201, 166, 120)
for box in [(108, 72, 285, 104), (31, 126, 148, 151), (177, 126, 300, 151),
            (31, 170, 148, 196), (177, 170, 300, 196), (22, 201, 298, 222)]:
    blank(images["heatPumps"], box, (12, 308), olive)
for box in [(108, 272, 285, 306), (31, 327, 148, 353), (177, 327, 300, 353),
            (31, 372, 148, 400), (177, 372, 300, 400), (22, 405, 298, 428)]:
    blank(images["heatPumps"], box, (12, 308), sand)

# Lower the divider and the second row, leaving more room below the first values.
pumps = images["heatPumps"]
row_shift = 5
for center_y, background, line_color in (
    (153, olive, (223, 173, 104)),
    (354, sand, (144, 84, 22)),
):
    blank(pumps, (157, center_y - 43, 163, center_y - 3), (40, 145), background)
    blank(pumps, (157, center_y + 3, 163, center_y + 43), (40, 145), background)
    blank(pumps, (21, center_y - 2, 299, center_y + 2), (25, 295), background)
    for left, right in ((32, 54), (177, 245)):
        top, bottom = center_y + 4, center_y + 17
        caption = pumps.crop((left, top, right, bottom))
        blank(pumps, (left, top, right - 1, bottom - 1), (70, 145), background)
        pumps.paste(caption, (left, top + row_shift))
    draw = ImageDraw.Draw(pumps)
    draw.line((23, center_y + row_shift, 296, center_y + row_shift), fill=line_color)
    draw.line((159, center_y - 41, 159, center_y + 41 + row_shift), fill=line_color)

# History page: remove example curves, heating band and bottom live values.
brown = (61, 35, 25)
# Clear the full plot, including its original tick labels.  Rebuilding the
# grid and ticks in LVGL is more reliable than trying to erase only the curves.
blank(images["heatHistory"], (12, 169, 308, 326), (12, 308), brown)
blank(images["heatHistory"], (81, 340, 305, 361), (12, 308), brown)
blank(images["heatHistory"], (43, 408, 109, 449), (12, 105), olive)
blank(images["heatHistory"], (150, 408, 212, 449), (112, 208), (158, 72, 43))
blank(images["heatHistory"], (247, 393, 313, 449), (215, 307), olive)

images["heatPumps"] = layout.reflow(images["heatPumps"], 43, [
    ((7, start, 313, end), (layout.LEFT, y, layout.WIDTH, height))
    for (start, end), (y, height) in zip(((43, 236), (241, 443)), layout.PUMP_ROWS)
])
settings_placements = []
for (start, end), (y, height) in zip(((61, 190), (197, 326)), layout.SETTINGS_ROWS):
    settings_placements.extend([
        ((7, start, 158, end), (layout.LEFT, y, layout.COLUMN, height)),
        ((164, start, 313, end), (layout.RIGHT, y, layout.COLUMN, height)),
    ])
y, height = layout.SETTINGS_ROWS[-1]
settings_placements.append(((7, 333, 313, 445), (layout.LEFT, y, layout.WIDTH, height)))
images["settings"] = layout.reflow(images["settings"], 61, settings_placements)

PREVIEW.mkdir(parents=True, exist_ok=True)
for name, image in images.items():
    image.save(PREVIEW / f"{name}.png")

OUT_H.write_text(
    "#pragma once\n\n#include <lvgl.h>\n\n"
    "extern const lv_img_dsc_t lightingMockupAsset;\n"
    "extern const lv_img_dsc_t heatPumpsMockupAsset;\n"
    "extern const lv_img_dsc_t heatHistoryMockupAsset;\n"
    "extern const lv_img_dsc_t settingsMockupAsset;\n"
)

with OUT_CPP.open("w") as output:
    output.write('#include "SecondaryMockupAssets.h"\n\nnamespace {\n')
    for name, image in images.items():
        data = bytearray()
        for red, green, blue in image.getdata():
            rgb565 = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)
            data.extend((rgb565 & 0xFF, rgb565 >> 8))
        output.write(f"const uint8_t {name}Data[] = {{\n")
        for offset in range(0, len(data), 24):
            output.write("  " + ", ".join(f"0x{v:02x}" for v in data[offset:offset + 24]) + ",\n")
        output.write("};\n")
    output.write("}  // namespace\n\n")
    for name in images:
        output.write(f"const lv_img_dsc_t {name}MockupAsset = "
                     f"{{{{LV_IMG_CF_TRUE_COLOR, 0, 0, 320, 480}}, sizeof({name}Data), {name}Data}};\n")
