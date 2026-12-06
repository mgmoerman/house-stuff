#!/usr/bin/env python3
"""Generate the 320x480 LVGL background from the approved design mock-up."""

from pathlib import Path
from statistics import median
from PIL import Image, ImageFilter

import dashboard_layout as layout

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT.parent / "esp32-wall-panel-mockups" / "warm-natural-portrait" / "01-general-320x480.png"
OUTPUT_CPP = ROOT / "src" / "GeneralMockupAsset.cpp"
OUTPUT_HEADER = ROOT / "include" / "GeneralMockupAsset.h"
PREVIEW = ROOT / "assets" / "general-mockup-template.png"


def heal_patch(image: Image.Image, reference: Image.Image,
               box: tuple[int, int, int, int],
               card_x: tuple[int, int],
               expected: tuple[int, int, int]) -> None:
    """Use each card row's median background, rejecting sparse text/icons."""
    left, top, right, bottom = box
    row_colors = []
    for y in range(top, bottom + 1):
        candidates = [reference.getpixel((x, y))
                      for x in range(card_x[0], card_x[1] + 1)]
        row = [pixel for pixel in candidates
               if sum((pixel[channel] - expected[channel]) ** 2
                      for channel in range(3)) < 75 ** 2]
        if not row:
            row = [expected]
        row_colors.append(tuple(round(median(pixel[channel] for pixel in row))
                                for channel in range(3)))
    smoothed = []
    for index in range(len(row_colors)):
        neighborhood = row_colors[max(0, index - 5):min(len(row_colors), index + 6)]
        smoothed.append(tuple(round(sum(color[channel] for color in neighborhood) /
                                    len(neighborhood)) for channel in range(3)))
    for y in range(top, bottom + 1):
        color = smoothed[y - top]
        for x in range(left, right + 1):
            image.putpixel((x, y), color)


def textured_patch(image: Image.Image, reference: Image.Image,
                   box: tuple[int, int, int, int],
                   card_box: tuple[int, int, int, int],
                   expected: tuple[int, int, int]) -> None:
    """Heal dynamic artwork while retaining the card's fine paper texture."""
    heal_patch(image, reference, box, (card_box[0], card_box[2]), expected)
    blurred = reference.filter(ImageFilter.GaussianBlur(2.2))
    residuals = []
    for y in range(card_box[1], card_box[3] + 1):
        for x in range(card_box[0], card_box[2] + 1):
            pixel = reference.getpixel((x, y))
            if sum((pixel[c] - expected[c]) ** 2 for c in range(3)) < 42 ** 2:
                smooth = blurred.getpixel((x, y))
                residuals.append(tuple(max(-12, min(12, pixel[c] - smooth[c]))
                                       for c in range(3)))
    left, top, right, bottom = box
    if not residuals:
        return
    for y in range(top, bottom + 1):
        for x in range(left, right + 1):
            base = image.getpixel((x, y))
            noise = residuals[((x * 37) ^ (y * 101) ^ (x * y * 3)) % len(residuals)]
            image.putpixel((x, y), tuple(max(0, min(255, base[c] + noise[c]))
                                         for c in range(3)))


image = Image.open(SOURCE).convert("RGB").resize((320, 480), Image.Resampling.LANCZOS)
reference = image.copy()

# Remove only changing content. Fixed artwork, headings, icons, separators,
# card geometry and typography remain literal pixels from the approved mock-up.
patches = [
    ((12, 4, 116, 38), (5, 314), (43, 19, 12)),        # clock
    ((13, 38, 226, 59), (5, 314), (43, 19, 12)),       # date
    ((273, 8, 313, 42), (5, 314), (43, 19, 12)),       # Wi-Fi
    ((64, 88, 149, 121), (12, 153), (158, 72, 43)),    # inside
    ((222, 88, 305, 121), (166, 308), (201, 166, 120)),# outside
    ((18, 220, 121, 247), (12, 308), (61, 35, 25)),    # period
    ((15, 248, 303, 352), (12, 308), (61, 35, 25)),    # plot
    ((61, 400, 149, 439), (12, 153), (76, 80, 45)),    # power
    ((219, 400, 305, 439), (166, 308), (158, 72, 43)), # heat pump
    ((115, 448, 205, 477), (5, 314), (43, 19, 12)),    # page indicators
]
for box, card_x, expected in patches:
    heal_patch(image, reference, box, card_x, expected)

textured_patch(image, reference, (12, 134, 139, 207), (12, 134, 308, 207),
               (76, 80, 45))
textured_patch(image, reference, (154, 161, 305, 207), (12, 134, 308, 207),
               (76, 80, 45))

# Extra breathing room below the date. Move the complete card
# stack as a unit so every internal alignment remains identical to the mock-up.
card_stack = image.crop((0, 61, 320, 443))
image.paste(card_stack, (0, 65))
for x in range(320):
    for y in range(61, 65):
        image.putpixel((x, y), image.getpixel((x, 60)))

image = layout.reflow(image, 65, [
    ((7, 65, 158, 132), (layout.LEFT, layout.HOME_TEMPERATURE[0], layout.COLUMN, layout.HOME_TEMPERATURE[1])),
    ((162, 65, 313, 132), (layout.RIGHT, layout.HOME_TEMPERATURE[0], layout.COLUMN, layout.HOME_TEMPERATURE[1])),
    ((7, 136, 313, 215), (layout.LEFT, layout.HOME_WEATHER[0], layout.WIDTH, layout.HOME_WEATHER[1])),
    ((7, 372, 158, 446), (layout.LEFT, layout.HOME_POWER[0], layout.COLUMN, layout.HOME_POWER[1])),
])
layout.write_firmware_layout()

PREVIEW.parent.mkdir(parents=True, exist_ok=True)
image.save(PREVIEW)

pixels = bytearray()
for red, green, blue in image.getdata():
    rgb565 = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)
    pixels.extend((rgb565 & 0xFF, rgb565 >> 8))

OUTPUT_HEADER.write_text(
    "#pragma once\n\n#include <lvgl.h>\n\nextern const lv_img_dsc_t generalMockupAsset;\n"
)

with OUTPUT_CPP.open("w") as output:
    output.write('#include "GeneralMockupAsset.h"\n\n')
    output.write("namespace {\nconst uint8_t generalMockupData[] = {\n")
    for offset in range(0, len(pixels), 24):
        chunk = pixels[offset:offset + 24]
        output.write("  " + ", ".join(f"0x{value:02x}" for value in chunk) + ",\n")
    output.write("};\n}  // namespace\n\n")
    output.write("const lv_img_dsc_t generalMockupAsset = {\n")
    output.write("  {LV_IMG_CF_TRUE_COLOR, 0, 0, 320, 480},\n")
    output.write("  sizeof(generalMockupData),\n  generalMockupData\n};\n")
