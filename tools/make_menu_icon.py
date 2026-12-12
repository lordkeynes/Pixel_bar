#!/usr/bin/env python3
"""Draw the launcher menu icon: a beer mug with a head on it.

    python3 tools/make_menu_icon.py

Same rules as Pixel Town's icon, because a Pebble `menuIcon` is a mask, not a
picture: opaque BLACK on transparent, exactly two pixel values, drawn straight
at 25x25 in whole pixels with no resizing.

The face is a crowded bar, and a crowd at 25px is mud. The mug is the one
object that says "bar" on its own. The head of foam spills over the rim in
three bumps, because a flat-topped mug is a jar; and the handle is drawn as an
open loop on the right, because a solid handle reads as a second container.
The body has two clear vertical slots so the glass looks like glass rather
than a black can.
"""

import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "resources", "images", "menu_icon.png")

ART = [
    ".........................",
    "....###..####..###.......",
    "...#####.#####.####......",
    "..##################.....",
    "..##################.....",
    "...################......",
    "...################......",
    "...################......",
    "...##..########..######..",
    "...##..########..##...##.",
    "...##..########..##...##.",
    "...##..########..##...##.",
    "...##..########..##...##.",
    "...##..########..##...##.",
    "...##..########..##...##.",
    "...##..########..##...##.",
    "...##..########..##...##.",
    "...##..########..#####...",
    "...##..########..##......",
    "...##..########..##......",
    "...################......",
    "...################......",
    "..##################.....",
    "..##################.....",
    ".........................",
]


def main():
    assert len(ART) == 25 and all(len(r) == 25 for r in ART), "icon must be 25x25"
    img = Image.new("RGBA", (25, 25), (0, 0, 0, 0))
    for y, row in enumerate(ART):
        for x, ch in enumerate(row):
            if ch == "#":
                img.putpixel((x, y), (0, 0, 0, 255))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    img.save(OUT)
    print("wrote", os.path.relpath(OUT))


if __name__ == "__main__":
    main()
