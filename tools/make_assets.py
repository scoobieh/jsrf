#!/usr/bin/env python3
"""Regenerate original geometric package artwork. Requires Pillow (build-time only)."""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "Assets"
BACKGROUND = (11, 18, 27, 255)
ACCENT = (255, 174, 69, 255)
WHITE = (243, 247, 251, 255)


def mark(size: int) -> Image.Image:
    image = Image.new("RGBA", (300, 300), BACKGROUND)
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle((8, 8, 292, 292), radius=52, fill=(20, 34, 49, 255))
    for y in (94, 137, 180):
        draw.rounded_rectangle((42, y, 108, y + 18), radius=9, fill=WHITE)
    draw.rounded_rectangle((128, 65, 229, 99), radius=8, fill=ACCENT)
    draw.rounded_rectangle((190, 78, 229, 203), radius=8, fill=ACCENT)
    draw.arc((104, 127, 229, 252), start=0, end=180, fill=ACCENT, width=39)
    draw.rounded_rectangle((104, 185, 143, 214), radius=8, fill=ACCENT)
    return image.resize((size, size), Image.Resampling.LANCZOS)


def wide(width: int, height: int) -> Image.Image:
    image = Image.new("RGBA", (width, height), BACKGROUND)
    logo = mark(min(height - 48, 220))
    image.alpha_composite(logo, ((width - logo.width) // 2, (height - logo.height) // 2))
    return image


def main():
    ASSETS.mkdir(exist_ok=True)
    for name, size in {
        "StoreLogo.png": 50,
        "Square44x44Logo.png": 44,
        "Square71x71Logo.png": 71,
        "Square150x150Logo.png": 150,
    }.items():
        mark(size).save(ASSETS / name)
    wide(310, 150).save(ASSETS / "Wide310x150Logo.png")
    wide(620, 300).save(ASSETS / "SplashScreen.png")
    print("Generated six original package images; no game artwork is included.")


if __name__ == "__main__":
    main()
