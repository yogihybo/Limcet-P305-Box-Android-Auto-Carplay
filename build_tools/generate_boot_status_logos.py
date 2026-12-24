#!/usr/bin/env python3
"""Draw the four startup pictures U-Boot shows, in image/boot/.

    bootlogo.raw         "Loaded U-Boot"   first picture, from ark_show_bootlogo()
    bootlogo_sd.raw      "Loading SD"      bootmmc
    bootlogo_usb.raw     "Loading USB"     bootusb
    bootlogo_nand.raw    "Loading NAND"    nandboot (the stock firmware)

The README explains these messages to users, so keep the two in step.
Each file is 800x480, 4 bytes per pixel (blue, green, red, 0xFF), top row first.

Usage: python3 build_tools/generate_boot_status_logos.py [--preview FILE.png]
"""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONTS = ROOT / "custom_ui/assets/fonts"
OUT_DIR = ROOT / "image/boot"

W, H = 800, 480
NAME = "Limcet Auto"
BG_TOP = (14, 16, 20)
BG_BOTTOM = (30, 33, 40)
TEXT = (235, 236, 238)
ACCENT = (138, 180, 248)  # accent_primary() in custom_ui's theme.h

VARIANTS = [
    ("bootlogo.raw", "Loaded U-Boot"),
    ("bootlogo_sd.raw", "Loading SD"),
    ("bootlogo_usb.raw", "Loading USB"),
    ("bootlogo_nand.raw", "Loading NAND"),
]


def render(status):
    img = Image.new("RGB", (W, H))
    draw = ImageDraw.Draw(img)
    for y in range(H):
        t = y / (H - 1)
        draw.line([(0, y), (W, y)],
                  fill=tuple(int(a + (b - a) * t) for a, b in zip(BG_TOP, BG_BOTTOM)))
    name_font = ImageFont.truetype(str(FONTS / "Roboto-Medium.ttf"), 84)
    status_font = ImageFont.truetype(str(FONTS / "Roboto-Regular.ttf"), 32)
    draw.text((W // 2, 200), NAME, font=name_font, fill=TEXT, anchor="mm")
    draw.rounded_rectangle([W // 2 - 48, 268, W // 2 + 48, 273], radius=2, fill=ACCENT)
    draw.text((W // 2, 326), status, font=status_font, fill=TEXT, anchor="mm")
    return img


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--preview", help="also save all four pictures side by side as a PNG")
    args = ap.parse_args()
    sheet = Image.new("RGB", (W * 2, H * 2))
    for i, (filename, status) in enumerate(VARIANTS):
        img = render(status)
        sheet.paste(img, ((i % 2) * W, (i // 2) * H))
        (OUT_DIR / filename).write_bytes(img.convert("RGBA").tobytes("raw", "BGRA"))
        print(f"{OUT_DIR / filename}: {status}")
    if args.preview:
        sheet.save(args.preview)


if __name__ == "__main__":
    main()
