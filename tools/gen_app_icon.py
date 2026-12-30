#!/usr/bin/env python3
"""Generate crisp launcher, store icons, and marketing banner for Simple Modular.

Outputs:
  resources/images/menu_icon.png   25x25    crisp bento grid mark with dark halo
  store/icon.png                   144x144  Obsidian Blue Bento icon (Antonio)
  store/icon_144.png               144x144  copy of store/icon.png
  store/icon_80.png                80x80    medium store icon
  store/icon_48.png                48x48    small store icon
  store/banner_720x320.png         720x320  App Store marketing banner

Run with:
  uv run --with Pillow python3 tools/gen_app_icon.py
"""

import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.join(os.path.dirname(__file__), "..")
IMG_DIR = os.path.join(ROOT, "resources", "images")
STORE_DIR = os.path.join(ROOT, "store")
SHOT_DIR = os.path.join(STORE_DIR, "screenshots")
ANTONIO_PATH = os.path.join(ROOT, "resources", "fonts", "Antonio-Regular.ttf")

SANS_BOLD_CANDIDATES = [
    "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
    "/System/Library/Fonts/SFNS.ttf",
]
SANS_REG_CANDIDATES = [
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/SFNS.ttf",
]

WHITE = (255, 255, 255, 255)
CYAN = (56, 189, 248, 255)
GREEN = (56, 217, 124, 255)
AMBER = (255, 176, 32, 255)
MUTED = (168, 182, 204, 255)
DARK = (10, 14, 22, 255)
TILE_BG = (10, 14, 22, 255)
TILE_OUTLINE = (74, 85, 104, 255)
CLEAR = (0, 0, 0, 0)


def load_font(paths, size):
    for p in paths:
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def vertical_gradient(w, h, top_rgb, bot_rgb):
    grad = Image.new("RGBA", (1, h))
    px = grad.load()
    for y in range(h):
        t = y / max(1, h - 1)
        r = int(round(top_rgb[0] + (bot_rgb[0] - top_rgb[0]) * t))
        g = int(round(top_rgb[1] + (bot_rgb[1] - top_rgb[1]) * t))
        b = int(round(top_rgb[2] + (bot_rgb[2] - top_rgb[2]) * t))
        px[0, y] = (r, g, b, 255)
    return grad.resize((w, h), Image.BILINEAR)


def rounded_mask(w, h, radius):
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, w - 1, h - 1), radius=radius, fill=255)
    return mask


def draw_tracked_text(draw, xy, text, font, fill, tracking=0):
    x, y = xy
    for ch in text:
        draw.text((x, y), ch, font=font, fill=fill)
        adv = draw.textlength(ch, font=font)
        x += adv + tracking
    return x


def make_menu_icon(size=25):
    ss = 8
    b = size * ss
    img = Image.new("RGBA", (b, b), CLEAR)
    d = ImageDraw.Draw(img)
    # Dark rounded outer pill so icon reads on both light and dark launchers
    d.rounded_rectangle(
        (ss * 1, ss * 1, b - ss * 1, b - ss * 1),
        radius=ss * 5,
        fill=DARK,
        outline=WHITE,
        width=int(ss * 1.4),
    )
    # Top date bar
    d.rounded_rectangle((ss * 6, ss * 4.5, b - ss * 6, ss * 6.5), radius=ss * 1, fill=WHITE)
    # Tall center time bars (4 slim strokes)
    for x in (5.0, 8.8, 13.8, 17.6):
        d.rounded_rectangle(
            (ss * x, ss * 8.5, ss * (x + 2.4), ss * 15.5),
            radius=ss * 0.8,
            fill=WHITE,
        )
    # 3 bottom bento pills
    for x in (4.0, 9.8, 15.6):
        d.rounded_rectangle(
            (ss * x, ss * 17.5, ss * (x + 5.0), ss * 21.0),
            radius=ss * 1.0,
            fill=WHITE,
        )
    return img.resize((size, size), Image.LANCZOS)


def make_store_icon(size=144):
    """Render master store icon at 576x576 (4x) and downsample cleanly."""
    master = 144
    ss = 4
    b = master * ss
    img = Image.new("RGBA", (b, b), CLEAR)

    # Obsidian vertical gradient squircle
    bg = vertical_gradient(b, b, (6, 9, 16), (17, 24, 39))
    mask = rounded_mask(b, b, int(b * 0.22))
    img.paste(bg, (0, 0), mask)

    d = ImageDraw.Draw(img)
    # Subtle outer border
    d.rounded_rectangle(
        (ss * 2, ss * 2, b - 1 - ss * 2, b - 1 - ss * 2),
        radius=int(b * 0.21),
        outline=(44, 59, 87, 255),
        width=ss * 2,
    )

    # Top cyan date pill
    d.rounded_rectangle((ss * 46, ss * 17, ss * 98, ss * 25), radius=ss * 4, fill=CYAN)

    # Real Antonio-Regular digits "10" and "09" with centered cyan square colon
    f_time = ImageFont.truetype(ANTONIO_PATH, int(ss * 63))
    hh = "10"
    mm = "09"
    bb_hh = f_time.getbbox(hh)
    bb_mm = f_time.getbbox(mm)
    w_hh = bb_hh[2] - bb_hh[0]
    w_mm = bb_mm[2] - bb_mm[0]
    h_hh = bb_hh[3] - bb_hh[1]
    colon_gap = ss * 16
    total_w = w_hh + colon_gap + w_mm

    start_x = (b - total_w) // 2
    target_cy = ss * 62
    y_hh = target_cy - h_hh // 2 - bb_hh[1]
    y_mm = target_cy - (bb_mm[3] - bb_mm[1]) // 2 - bb_mm[1]

    d.text((start_x - bb_hh[0], y_hh), hh, font=f_time, fill=WHITE)
    d.text((start_x + w_hh + colon_gap - bb_mm[0], y_mm), mm, font=f_time, fill=WHITE)

    # Square cyan colon dots optically centered in gap
    dot_sz = ss * 6
    cx_col = start_x + w_hh + colon_gap // 2
    d.rectangle(
        (cx_col - dot_sz // 2, target_cy - ss * 11 - dot_sz // 2,
         cx_col + dot_sz // 2, target_cy - ss * 11 + dot_sz // 2),
        fill=CYAN,
    )
    d.rectangle(
        (cx_col - dot_sz // 2, target_cy + ss * 11 - dot_sz // 2,
         cx_col + dot_sz // 2, target_cy + ss * 11 + dot_sz // 2),
        fill=CYAN,
    )

    # 3 Bottom outline-only Bento tiles matching watchface default
    accents = [CYAN, GREEN, AMBER]
    pcts = [0.65, 0.84, 0.68]
    for i, (ac, pct) in enumerate(zip(accents, pcts)):
        x0 = ss * (14 + i * 40)
        x1 = x0 + ss * 34
        y0, y1 = ss * 98, ss * 128
        d.rounded_rectangle(
            (x0, y0, x1, y1),
            radius=ss * 6,
            fill=TILE_BG,
            outline=TILE_OUTLINE,
            width=int(ss * 1.4),
        )
        # Accent header bar
        d.rounded_rectangle(
            (x0 + ss * 9, y0 + ss * 5.5, x1 - ss * 9, y0 + ss * 9.5),
            radius=ss * 2,
            fill=ac,
        )
        # White value bar
        d.rounded_rectangle(
            (x0 + ss * 6, y0 + ss * 13.5, x1 - ss * 6, y0 + ss * 18.5),
            radius=ss * 2,
            fill=WHITE,
        )
        # Bottom progress bar
        bx0, bx1 = x0 + ss * 5, x1 - ss * 5
        d.rounded_rectangle((bx0, y1 - ss * 6, bx1, y1 - ss * 3), radius=ss * 1.2, fill=(38, 48, 66, 255))
        d.rounded_rectangle(
            (bx0, y1 - ss * 6, int(bx0 + (bx1 - bx0) * pct), y1 - ss * 3),
            radius=ss * 1.2,
            fill=ac,
        )

    return img.resize((size, size), Image.LANCZOS)


def make_round_watch(shot_path, diam):
    """Frame a round Pebble screenshot (gabbro) in a matte metallic bezel."""
    bezel_pad = max(8, diam // 14)
    total = diam + bezel_pad * 2
    watch = Image.new("RGBA", (total, total), CLEAR)
    d = ImageDraw.Draw(watch)

    # Outer metallic bezel + subtle inner rim highlight
    d.ellipse((0, 0, total - 1, total - 1), fill=(24, 32, 48, 255), outline=(52, 68, 96, 255), width=2)
    d.ellipse(
        (bezel_pad - 3, bezel_pad - 3, total - bezel_pad + 2, total - bezel_pad + 2),
        fill=(0, 0, 0, 255),
        outline=(38, 50, 72, 255),
        width=2,
    )

    shot = Image.open(shot_path).convert("RGBA").resize((diam, diam), Image.LANCZOS)
    cmask = Image.new("L", (diam, diam), 0)
    ImageDraw.Draw(cmask).ellipse((0, 0, diam - 1, diam - 1), fill=255)
    watch.paste(shot, (bezel_pad, bezel_pad), cmask)
    return watch


def make_rect_watch(shot_path, scr_w, scr_h):
    """Frame a rectangular Pebble screenshot (emery) in a sleek watch case."""
    pad_x = int(scr_w * 0.085)
    pad_y = int(scr_w * 0.095)
    btn_w = max(5, int(scr_w * 0.032))
    case_w = scr_w + pad_x * 2
    case_h = scr_h + pad_y * 2
    total_w = case_w + btn_w + 4

    watch = Image.new("RGBA", (total_w, case_h), CLEAR)
    d = ImageDraw.Draw(watch)

    # Subtle right-side button nubs (Up, Select, Down)
    bx0 = case_w - 2
    bx1 = case_w + btn_w
    for frac, bh_frac in ((0.24, 0.12), (0.50, 0.14), (0.76, 0.12)):
        cy = int(case_h * frac)
        hh = int(case_h * bh_frac / 2)
        d.rounded_rectangle((bx0, cy - hh, bx1, cy + hh), radius=btn_w // 2, fill=(44, 58, 82, 255))

    # Watch case
    case_r = int(scr_w * 0.16)
    d.rounded_rectangle(
        (0, 0, case_w - 1, case_h - 1),
        radius=case_r,
        fill=(22, 30, 44, 255),
        outline=(64, 82, 114, 255),
        width=2,
    )
    # Recessed black screen border
    scr_r = max(6, int(scr_w * 0.06))
    d.rounded_rectangle(
        (pad_x - 3, pad_y - 3, pad_x + scr_w + 2, pad_y + scr_h + 2),
        radius=scr_r + 2,
        fill=(0, 0, 0, 255),
        outline=(34, 44, 64, 255),
        width=2,
    )

    shot = Image.open(shot_path).convert("RGBA").resize((scr_w, scr_h), Image.LANCZOS)
    smask = rounded_mask(scr_w, scr_h, scr_r)
    watch.paste(shot, (pad_x, pad_y), smask)
    return watch


def paste_with_shadow(base, overlay, xy, offset=(0, 14), blur=22, alpha=170):
    ow, oh = overlay.size
    pad = blur * 2
    sh = Image.new("RGBA", (ow + pad * 2, oh + pad * 2), CLEAR)
    a = overlay.split()[3].point(lambda v: int(v * alpha / 255))
    sh.paste((0, 0, 0, 255), (pad, pad), a)
    sh = sh.filter(ImageFilter.GaussianBlur(blur))
    base.alpha_composite(sh, (xy[0] - pad + offset[0], xy[1] - pad + offset[1]))
    base.alpha_composite(overlay, xy)


def make_banner():
    """Render 720x320 App Store marketing banner at 2x (1440x640) and downsample."""
    s = 2
    w, h = 720 * s, 320 * s
    canvas = vertical_gradient(w, h, (6, 9, 17), (13, 21, 38))

    # Soft radial cyan ambient glow behind watches on right
    glow = Image.new("RGBA", (w, h), CLEAR)
    gd = ImageDraw.Draw(glow)
    gx, gy = 545 * s, 165 * s
    for r, a in ((280 * s, 18), (210 * s, 26), (140 * s, 34), (80 * s, 24)):
        gd.ellipse((gx - r, gy - r, gx + r, gy + r), fill=(56, 189, 248, a))
    glow = glow.filter(ImageFilter.GaussianBlur(42 * s))
    canvas.alpha_composite(glow)

    # Subtle top & bottom accent hairline bars
    d = ImageDraw.Draw(canvas)
    d.rectangle((0, 0, w, 3 * s), fill=(56, 189, 248, 120))
    d.rectangle((0, h - 2 * s, w, h), fill=(38, 52, 78, 180))

    # --- Right side: real watch screenshots in realistic bezels ---
    round_shot = os.path.join(SHOT_DIR, "gabbro_2_page2.png")
    rect_shot = os.path.join(SHOT_DIR, "emery_1_page1.png")

    round_watch = make_round_watch(round_shot, diam=166 * s)
    rw_x = 614 * s - round_watch.size[0] // 2
    rw_y = 162 * s - round_watch.size[1] // 2
    paste_with_shadow(canvas, round_watch, (rw_x, rw_y), offset=(0, 10 * s), blur=18 * s, alpha=155)

    rect_watch = make_rect_watch(rect_shot, scr_w=148 * s, scr_h=169 * s)
    ew_x = 358 * s
    ew_y = 160 * s - rect_watch.size[1] // 2
    paste_with_shadow(canvas, rect_watch, (ew_x, ew_y), offset=(8 * s, 12 * s), blur=20 * s, alpha=190)

    # --- Left side: clean brand typography & 3 feature pills ---
    d = ImageDraw.Draw(canvas)
    f_eyebrow = load_font(SANS_BOLD_CANDIDATES, 11 * s)
    f_title = ImageFont.truetype(ANTONIO_PATH, 62 * s)
    f_sub = load_font(SANS_REG_CANDIDATES, 13 * s)
    f_pill = load_font(SANS_BOLD_CANDIDATES, 10 * s)

    lx = 36 * s
    # Eyebrow label
    draw_tracked_text(d, (lx, 36 * s), "PEBBLE WATCHFACE", f_eyebrow, CYAN, tracking=2.6 * s)

    # Stacked hero title in Antonio-Regular with pixel-exact spacing
    t1 = "SIMPLE"
    t2 = "MODULAR"
    bb1 = f_title.getbbox(t1)
    bb2 = f_title.getbbox(t2)
    ink_top_1 = 64 * s
    ink_bot_1 = ink_top_1 + (bb1[3] - bb1[1])
    d.text((lx - bb1[0], ink_top_1 - bb1[1]), t1, font=f_title, fill=WHITE)

    ink_top_2 = ink_bot_1 + 10 * s
    ink_bot_2 = ink_top_2 + (bb2[3] - bb2[1])
    d.text((lx - bb2[0], ink_top_2 - bb2[1]), t2, font=f_title, fill=WHITE)

    # Short cyan accent underline below title
    rule_y = ink_bot_2 + 13 * s
    d.rounded_rectangle((lx, rule_y, lx + 42 * s, rule_y + 3 * s), radius=2 * s, fill=CYAN)

    # Subtitle
    d.text((lx, rule_y + 13 * s), "Anti-aliased tall clock & 5 plugin complications", font=f_sub, fill=MUTED)

    # 3 clean outline feature pills along bottom-left
    pills = [
        ("5 Complications", CYAN),
        ("3 Pages", GREEN),
        ("Custom Colors", AMBER),
    ]
    px = lx
    py = 264 * s
    pill_h = 26 * s
    for label, col in pills:
        tw = d.textlength(label, font=f_pill)
        pw = int(tw + 28 * s)
        d.rounded_rectangle(
            (px, py, px + pw, py + pill_h),
            radius=pill_h // 2,
            fill=(10, 15, 26, 230),
            outline=(col[0], col[1], col[2], 150),
            width=int(1.5 * s),
        )
        dot_r = 3 * s
        d.ellipse((px + 10 * s - dot_r, py + pill_h // 2 - dot_r,
                   px + 10 * s + dot_r, py + pill_h // 2 + dot_r), fill=col)
        bbp = f_pill.getbbox(label)
        ty = py + (pill_h - (bbp[3] - bbp[1])) // 2 - bbp[1]
        d.text((px + 18 * s, ty), label, font=f_pill, fill=WHITE)
        px += pw + 8 * s

    return canvas.resize((720, 320), Image.LANCZOS)


def main():
    os.makedirs(IMG_DIR, exist_ok=True)
    os.makedirs(STORE_DIR, exist_ok=True)

    make_menu_icon(25).save(os.path.join(IMG_DIR, "menu_icon.png"))

    icon_144 = make_store_icon(144)
    icon_144.save(os.path.join(STORE_DIR, "icon.png"))
    icon_144.save(os.path.join(STORE_DIR, "icon_144.png"))
    icon_144.resize((80, 80), Image.LANCZOS).save(os.path.join(STORE_DIR, "icon_80.png"))
    icon_144.resize((48, 48), Image.LANCZOS).save(os.path.join(STORE_DIR, "icon_48.png"))

    make_banner().save(os.path.join(STORE_DIR, "banner_720x320.png"))

    print("wrote menu_icon.png, store/icon{,_144,_80,_48}.png, and store/banner_720x320.png")


if __name__ == "__main__":
    main()
