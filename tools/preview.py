#!/usr/bin/env python3
"""Render Pixel Bar on the host, at any date, minute and weather.

    python3 tools/preview.py                 # every scene, every platform
    python3 tools/preview.py stpat           # one scene
    python3 tools/preview.py --list

Writes shots/<platform>/<scene>.png at native size, plus shots/sheet.png.

Pixel Town shoots its store images in the emulator. Here the emulator would
not answer its first handshake, and even when it runs, `emu-set-time` no-ops,
so the big nights this face exists for (Blackout Wednesday, St. Patrick's,
midnight on New Year's Eve) cannot be reached by waiting. So this compiles the
real src/c/main.c natively against tools/preview_stub/pebble.h — a stand-in
that puts fills in a 64-colour frame buffer and logs text calls — with time()
pinned to the scene's moment.

Everything the scene draws is exact. The status plate, clock and bottom row
are system fonts the host does not have, so they are lettered in DejaVu at
roughly the right size: judge the layout from these, not the typography.
"""
import os
import subprocess
import sys
import tempfile
from datetime import datetime, timezone

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
STUB = os.path.join(HERE, "preview_stub")
OUT = os.path.join(ROOT, "shots")

PLATFORMS = {  # name: (w, h, round, define)
    "emery": (200, 228, False, "PBL_PLATFORM_EMERY"),
    "basalt": (144, 168, False, "PBL_PLATFORM_BASALT"),
    "gabbro": (260, 260, True, "PBL_PLATFORM_GABBRO"),
}

# name: (date, hh:mm, WMO weather code, temp F, caption)
SCENES = {
    "01_friday":   ("2026-12-11", "22:40", 1, 38, "a regular Friday, December"),
    "02_tuesday":  ("2026-12-15", "21:00", 1, 41, "a regular Tuesday"),
    "03_blackout": ("2026-11-25", "23:10", 3, 45, "Blackout Wednesday"),
    "04_stpat":    ("2027-03-17", "15:30", 2, 52, "St. Patrick's, mid-afternoon"),
    "05_nye":      ("2026-12-31", "23:59", 0, 28, "midnight, New Year's Eve"),
    "06_santacon": ("2026-12-12", "16:00", 0, 34, "SantaCon"),
    "07_superbowl": ("2027-02-14", "19:30", 0, 30, "Super Bowl Sunday"),
    "08_closed":   ("2026-12-12", "09:00", 0, 29, "shut, opening at 11"),
    "09_rain":     ("2026-12-16", "21:30", 63, 44, "a rainy Wednesday"),
    "10_lastcall": ("2026-12-12", "01:40", 0, 30, "last call"),
    "11_halloween": ("2026-10-31", "22:30", 0, 50, "Halloween"),
    # what's on the TV
    "12_worldcup": ("2026-06-20", "15:30", 1, 81, "World Cup, a Saturday afternoon"),
    "13_baseball": ("2026-08-05", "19:40", 0, 84, "midsummer baseball"),
    "14_hockey":   ("2027-01-21", "20:30", 71, 22, "a January Thursday, hockey"),
    "15_hoops":    ("2027-01-20", "20:30", 3, 25, "a January Wednesday, the NBA"),
    "16_indy500":  ("2026-05-24", "13:30", 0, 76, "Indy 500 day"),
    "17_daytona":  ("2027-02-21", "16:00", 1, 41, "Daytona 500"),
    "18_derby":    ("2026-05-02", "18:50", 0, 68, "Derby day"),
    "19_masters":  ("2026-04-12", "17:00", 0, 66, "the Masters, final round"),
    "20_madness":  ("2026-03-20", "14:30", 2, 49, "March Madness, first round"),
    "21_mnf":      ("2026-10-12", "21:00", 0, 55, "Monday Night Football"),
    "22_xmas":     ("2026-12-25", "17:30", 71, 30, "Christmas Day, the NBA"),
    "23_soccer":   ("2026-11-21", "11:30", 3, 40, "Saturday morning soccer"),
}

FONTS = {
    "LECO_42": ("DejaVuSans-Bold.ttf", 38, 4),
    "LECO_32": ("DejaVuSans-Bold.ttf", 29, 3),
    "GOTHIC_14": ("DejaVuSans.ttf", 11, 2),
    "GOTHIC_14_BOLD": ("DejaVuSans-Bold.ttf", 11, 2),
    "GOTHIC_18_BOLD": ("DejaVuSans-Bold.ttf", 14, 2),
}
FONT_DIR = "/usr/share/fonts/truetype/dejavu"


def colour(argb):
    return (((argb >> 4) & 3) * 85, ((argb >> 2) & 3) * 85, (argb & 3) * 85)


def build(platform, tmp):
    w, h, _, define = PLATFORMS[platform]
    exe = os.path.join(tmp, "pv_" + platform)
    subprocess.check_call([
        "gcc", "-O1", "-w", "-I", STUB, "-I", os.path.join(ROOT, "src", "c"),
        "-D" + define, "-DPBL_DISPLAY_WIDTH=%d" % w, "-DPBL_DISPLAY_HEIGHT=%d" % h,
        "-include", os.path.join(STUB, "pebble.h"),
        os.path.join(STUB, "harness.c"), "-o", exe])
    return exe


def render(exe, platform, scene, tmp):
    date, hhmm, code, temp, _ = SCENES[scene]
    when = datetime.strptime(date + " " + hhmm, "%Y-%m-%d %H:%M").replace(tzinfo=timezone.utc)
    epoch = int(when.timestamp())
    ppm, txt = os.path.join(tmp, "f.ppm"), os.path.join(tmp, "f.txt")
    env = dict(os.environ, TZ="UTC")
    subprocess.check_call([exe, str(epoch), str(epoch // 60), str(code), str(temp), "1", ppm, txt], env=env)
    img = Image.open(ppm).convert("RGB")
    d = ImageDraw.Draw(img)
    for line in open(txt, encoding="utf-8", errors="replace"):
        argb, font, x, y, rw, rh, align, text = line.rstrip("\n").split("\t", 7)
        name, size, drop = FONTS.get(font, ("DejaVuSans.ttf", 11, 2))
        f = ImageFont.truetype(os.path.join(FONT_DIR, name), size)
        x, y, rw, align = int(x), int(y), int(rw), int(align)
        tw = d.textlength(text, font=f)
        tx = x if align == 0 else (x + (rw - tw) / 2 if align == 1 else x + rw - tw)
        d.text((tx, y + drop), text, font=f, fill=colour(int(argb)))
    w, h, rnd, _ = PLATFORMS[platform]
    if rnd:
        mask = Image.new("L", (w, h), 0)
        ImageDraw.Draw(mask).ellipse((0, 0, w - 1, h - 1), fill=255)
        bg = Image.new("RGB", (w, h), (40, 40, 40))
        img = Image.composite(img, bg, mask)
    return img


def main():
    args = sys.argv[1:]
    if "--list" in args:
        for k, v in SCENES.items():
            print("%-13s %s %s  %s" % (k, v[0], v[1], v[4]))
        return
    scenes = [s for s in SCENES if not args or any(a in s for a in args)]
    plats = [p for p in PLATFORMS if not args or p in args] or list(PLATFORMS)
    if not scenes:
        scenes = list(SCENES)
    shots = {}
    with tempfile.TemporaryDirectory() as tmp:
        for p in plats:
            exe = build(p, tmp)
            os.makedirs(os.path.join(OUT, p), exist_ok=True)
            for s in scenes:
                img = render(exe, p, s, tmp)
                img.save(os.path.join(OUT, p, s + ".png"))
                shots[(p, s)] = img
    # Contact sheet at 2x, NEAREST, one row per platform.
    pad = 10
    rows = [[shots[(p, s)] for s in scenes] for p in plats]
    sw = max(sum(i.width * 2 + pad for i in r) for r in rows)
    sh = sum(max(i.height * 2 for i in r) + pad for r in rows)
    sheet = Image.new("RGB", (sw, sh), (34, 12, 18))
    y = 0
    for r in rows:
        x = 0
        for i in r:
            sheet.paste(i.resize((i.width * 2, i.height * 2), Image.NEAREST), (x, y))
            x += i.width * 2 + pad
        y += max(i.height * 2 for i in r) + pad
    sheet.save(os.path.join(OUT, "sheet.png"))
    print("wrote %d frames to %s" % (len(shots), os.path.relpath(OUT)))


if __name__ == "__main__":
    main()
