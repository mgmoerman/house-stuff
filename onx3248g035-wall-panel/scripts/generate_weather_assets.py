#!/usr/bin/env python3
"""Split the approved weather sprite sheet into LVGL true-color-alpha assets."""

from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets" / "weather" / "weather-sprite-source.png"
OUTPUT_CPP = ROOT / "src" / "WeatherAssets.cpp"
OUTPUT_HEADER = ROOT / "include" / "WeatherAssets.h"
PREVIEW_DIR = ROOT / "assets" / "weather" / "icons"
NAMES = ["sunny", "partlyCloudy", "overcast", "rain",
         "heavyRain", "snow", "fog", "thunderstorm"]
WIDTH, HEIGHT = 120, 72

sheet = Image.open(SOURCE).convert("RGBA")
PREVIEW_DIR.mkdir(parents=True, exist_ok=True)
assets = []
for index, name in enumerate(NAMES):
    col, row = index % 4, index // 4
    x1 = round(col * sheet.width / 4)
    x2 = round((col + 1) * sheet.width / 4)
    y1 = round(row * sheet.height / 2)
    y2 = round((row + 1) * sheet.height / 2)
    icon = sheet.crop((x1, y1, x2, y2))
    alpha = icon.getchannel("A").point(lambda value: 0 if value < 96 else value)
    icon.putalpha(alpha)
    bounds = alpha.getbbox()
    if bounds:
        icon = icon.crop(bounds)
    icon.thumbnail((WIDTH - 8, HEIGHT - 6), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    canvas.alpha_composite(icon, ((WIDTH - icon.width) // 2, (HEIGHT - icon.height) // 2))
    canvas.save(PREVIEW_DIR / f"{name}.png")
    assets.append((name, canvas))

OUTPUT_HEADER.write_text(
    "#pragma once\n\n#include <lvgl.h>\n\n"
    "enum WeatherIconId { WEATHER_SUNNY, WEATHER_PARTLY_CLOUDY, WEATHER_OVERCAST, "
    "WEATHER_RAIN, WEATHER_HEAVY_RAIN, WEATHER_SNOW, WEATHER_FOG, "
    "WEATHER_THUNDERSTORM, WEATHER_ICON_COUNT };\n"
    "extern const lv_img_dsc_t *const weatherIconAssets[WEATHER_ICON_COUNT];\n"
)

with OUTPUT_CPP.open("w") as output:
    output.write('#include "WeatherAssets.h"\n\nnamespace {\n')
    for name, canvas in assets:
        data = bytearray()
        for red, green, blue, alpha_value in canvas.getdata():
            rgb565 = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)
            data.extend((rgb565 & 0xFF, rgb565 >> 8, alpha_value))
        output.write(f"const uint8_t {name}Data[] = {{\n")
        for offset in range(0, len(data), 24):
            output.write("  " + ", ".join(f"0x{value:02x}" for value in data[offset:offset + 24]) + ",\n")
        output.write("};\n")
        output.write(f"const lv_img_dsc_t {name}Image = "
                     f"{{{{LV_IMG_CF_TRUE_COLOR_ALPHA, 0, 0, {WIDTH}, {HEIGHT}}}, "
                     f"sizeof({name}Data), {name}Data}};\n")
    output.write("}  // namespace\n\n")
    output.write("const lv_img_dsc_t *const weatherIconAssets[WEATHER_ICON_COUNT] = {\n")
    output.write("  " + ", ".join(f"&{name}Image" for name in NAMES) + "\n};\n")
