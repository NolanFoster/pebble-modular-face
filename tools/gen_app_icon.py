#!/usr/bin/env python3
"""Generate crisp launcher & store icons for Simple Modular watchface.

Outputs:
  resources/images/menu_icon.png   25x25   crisp bento grid mark with dark halo
  store/icon.png                   144x144 Obsidian Blue Bento Modular icon

Run with:
  uv run --with Pillow python3 tools/gen_app_icon.py
"""

import os
from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(__file__), "..")
IMG_DIR = os.path.join(ROOT, "resources", "images")
STORE_DIR = os.path.join(ROOT, "store")

WHITE = (255, 255, 255, 255)
CYAN = (56, 189, 248, 255)
GREEN = (56, 217, 124, 255)
AMBER = (255, 176, 32, 255)
DARK = (10, 14, 22, 255)
PILL = (20, 28, 44, 255)
BORDER = (52, 68, 96, 255)
CLEAR = (0, 0, 0, 0)


def make_menu_icon(size=25):
    ss = 8
    b = size * ss
    img = Image.new("RGBA", (b, b), CLEAR)
    d = ImageDraw.Draw(img)
    # Dark rounded outer pill so icon reads on both light and dark launchers
    d.rounded_rectangle((ss * 1, ss * 1, b - ss * 1, b - ss * 1), radius=ss * 5, fill=DARK, outline=WHITE, width=int(ss * 1.4))
    # Top date bar
    d.rounded_rectangle((ss * 6, ss * 4.5, b - ss * 6, ss * 6.5), radius=ss * 1, fill=WHITE)
    # Tall center time bars (4 slim strokes)
    for x in (5.0, 8.8, 13.8, 17.6):
        d.rounded_rectangle((ss * x, ss * 8.5, ss * (x + 2.4), ss * 15.5), radius=ss * 0.8, fill=WHITE)
    # 3 bottom bento pills
    for x in (4.0, 9.8, 15.6):
        d.rounded_rectangle((ss * x, ss * 17.5, ss * (x + 5.0), ss * 21.0), radius=ss * 1.0, fill=WHITE)
    return img.resize((size, size), Image.LANCZOS)


def make_store_icon(size=144):
    ss = 4
    b = size * ss
    img = Image.new("RGBA", (b, b), CLEAR)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, b - 1, b - 1), radius=int(b * 0.22), fill=DARK)
    # Subtle inner border
    d.rounded_rectangle((ss * 3, ss * 3, b - 1 - ss * 3, b - 1 - ss * 3),
                        radius=int(b * 0.19), outline=(42, 54, 78, 255), width=ss * 2)
    # Top cyan date pill
    d.rounded_rectangle((ss * 44, ss * 18, ss * 100, ss * 26), radius=ss * 4, fill=CYAN)
    # Tall slim time numerals silhouette (stylized "10:09")
    # "1"
    d.rounded_rectangle((ss * 22, ss * 38, ss * 32, ss * 88), radius=ss * 4, fill=WHITE)
    # "0"
    d.rounded_rectangle((ss * 41, ss * 38, ss * 65, ss * 88), radius=ss * 9, outline=WHITE, width=ss * 7)
    # ":"
    d.ellipse((ss * 70, ss * 51, ss * 76, ss * 57), fill=CYAN)
    d.ellipse((ss * 70, ss * 68, ss * 76, ss * 74), fill=CYAN)
    # "0"
    d.rounded_rectangle((ss * 81, ss * 38, ss * 105, ss * 88), radius=ss * 9, outline=WHITE, width=ss * 7)
    # "9"
    d.rounded_rectangle((ss * 111, ss * 38, ss * 124, ss * 65), radius=ss * 6, outline=WHITE, width=ss * 6)
    d.rounded_rectangle((ss * 118, ss * 44, ss * 124, ss * 88), radius=ss * 3, fill=WHITE)
    # 3 Bottom Bento Pill Tiles
    accents = [CYAN, GREEN, AMBER]
    pcts = [0.65, 0.84, 0.68]
    for i, (ac, pct) in enumerate(zip(accents, pcts)):
        x0 = ss * (14 + i * 40)
        x1 = x0 + ss * 34
        y0, y1 = ss * 98, ss * 128
        d.rounded_rectangle((x0, y0, x1, y1), radius=ss * 6, fill=PILL, outline=BORDER, width=ss * 1)
        d.rounded_rectangle((x0 + ss * 9, y0 + ss * 6, x1 - ss * 9, y0 + ss * 10), radius=ss * 2, fill=ac)
        d.rounded_rectangle((x0 + ss * 6, y0 + ss * 14, x1 - ss * 6, y0 + ss * 19), radius=ss * 2, fill=WHITE)
        # Bottom progress bar
        bx0, bx1 = x0 + ss * 5, x1 - ss * 5
        d.rounded_rectangle((bx0, y1 - ss * 6, bx1, y1 - ss * 3), radius=ss * 1, fill=(40, 50, 70, 255))
        d.rounded_rectangle((bx0, y1 - ss * 6, int(bx0 + (bx1 - bx0) * pct), y1 - ss * 3), radius=ss * 1, fill=ac)
    return img.resize((size, size), Image.LANCZOS)


def main():
    os.makedirs(IMG_DIR, exist_ok=True)
    os.makedirs(STORE_DIR, exist_ok=True)
    make_menu_icon(25).save(os.path.join(IMG_DIR, "menu_icon.png"))
    make_store_icon(144).save(os.path.join(STORE_DIR, "icon.png"))
    print("wrote resources/images/menu_icon.png and store/icon.png")


if __name__ == "__main__":
    main()
