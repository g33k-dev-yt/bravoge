"""Draws the BravoGE brand mark.

Outputs (Source/assets/branding/):
  logo.png             256x256 application icon (pixel "B" + pink editor caret)
  logo.ico             multi-size Windows icon (16..256)
  bravoge_wordmark.png "BRAVOGE" wordmark in the same 3x5 glyph grid Bravo uses

The letter B, the lime spine, the cream body and the pink accent come straight
from Bravo's branding, so the two read as one family; the caret and the 16px
pixel grid say "editor" instead of "console".

Run from the repo root:  python Source/tools/make_branding.py
"""

from __future__ import annotations

import pathlib

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "Source" / "assets" / "branding"

# Bravo palette (shared with the website and the BravoGE theme).
BG = (0x17, 0x1A, 0x21)
PANEL = (0x22, 0x26, 0x31)
BORDER = (0x3C, 0x43, 0x56)
CREAM = (0xF1, 0xEB, 0xDD)
LIME = (0xB7, 0xF3, 0x4C)
PINK = (0xFF, 0x5C, 0x8D)
WARM = (0xF2, 0xB6, 0x6D)

# 16x16 master grid, scaled with nearest neighbour so every pixel stays crisp.
#   .  transparent        b  border          d  background      p  subtle grid
#   l  lime               c  cream           k  pink caret      w  warm pixel
COLORS = {
    "b": BORDER,
    "d": BG,
    "p": PANEL,
    "l": LIME,
    "c": CREAM,
    "k": PINK,
    "w": WARM,
}


def icon_grid() -> list[str]:
    """The icon as rows of palette letters, built from simple rectangles.

    Building it from rectangles keeps the layout editable (move the caret or
    the letter by changing one number) while still being a true pixel grid.
    """
    grid = [["." for _ in range(16)] for _ in range(16)]

    def rect(x: int, y: int, w: int, h: int, ch: str) -> None:
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if 0 <= xx < 16 and 0 <= yy < 16:
                    grid[yy][xx] = ch

    # Panel with a 1px border and knocked-out corners (pixel-rounded square).
    rect(1, 0, 14, 16, "b")
    rect(0, 1, 16, 14, "b")
    rect(1, 1, 14, 14, "d")
    grid[0][0] = grid[0][15] = "."
    grid[15][0] = grid[15][15] = "."

    # Faint checker in the background: the "pixel grid" of the editor canvas.
    for y in range(2, 14):
        for x in range(2, 14):
            if ((x // 2) + (y // 2)) % 2 == 0:
                grid[y][x] = "p"

    # The Bravo "B": 3x5 glyph at 2x, lime spine, cream bowls.
    b_rows = ["111", "101", "110", "101", "111"]
    for ry, row in enumerate(b_rows):
        for rx, cell in enumerate(row):
            if cell != "1":
                continue
            rect(2 + rx * 2, 3 + ry * 2, 2, 2, "l" if rx == 0 else "c")

    # The editor caret: pink, 2px wide, sitting where you would type.
    rect(10, 4, 2, 8, "k")
    # Small "unsaved" dot under the caret.
    rect(10, 12, 2, 1, "k")

    return ["".join(row) for row in grid]


def draw_icon(size: int) -> Image.Image:
    rows = icon_grid()
    assert len(rows) == 16 and all(len(r) == 16 for r in rows)
    base = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    px = base.load()
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch == ".":
                continue
            r, g, b = COLORS[ch]
            px[x, y] = (r, g, b, 255)
    return base.resize((size, size), Image.NEAREST)


def draw_icon_padded(size: int, padding: int) -> Image.Image:
    """Icon with a transparent margin, for ICO/PNG places that crop tightly."""
    inner = size - padding * 2
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.paste(draw_icon(inner), (padding, padding))
    return canvas


# ------------------------------------------------------------------ wordmark

WORD_GLYPHS = {
    "B": ["111", "101", "110", "101", "111"],
    "R": ["111", "101", "110", "101", "101"],
    "A": ["010", "101", "111", "101", "101"],
    "V": ["101", "101", "101", "101", "010"],
    "O": ["111", "101", "101", "101", "111"],
    "G": ["111", "100", "101", "101", "111"],
    "E": ["111", "100", "110", "100", "111"],
}


def draw_wordmark(scale: int = 12) -> Image.Image:
    """BRAVOGE in the 3x5 glyph grid: BRAVO lime, GE cream, pink baseline."""
    text = "BRAVOGE"
    pad = 2
    w = len(text) * 4 * scale + pad * 2
    h = 5 * scale + pad * 2 + 8
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for i, ch in enumerate(text):
        color = LIME if i < 5 else CREAM
        ox = pad + i * 4 * scale
        for y, row in enumerate(WORD_GLYPHS[ch]):
            for x, cell in enumerate(row):
                if cell != "1":
                    continue
                for dy in range(scale):
                    for dx in range(scale):
                        px[ox + x * scale + dx, pad + y * scale + dy] = color + (255,)
    for x in range(pad, w - pad):
        for dy in range(4):
            px[x, pad + 5 * scale + 2 + dy] = PINK + (255,)
    return img


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)

    logo = draw_icon(256)
    logo.save(OUT / "logo.png", optimize=True)
    print("wrote logo.png", logo.size)

    draw_icon(256).save(
        OUT / "logo.ico",
        sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
    )
    print("wrote logo.ico")

    word = draw_wordmark(12)
    word.save(OUT / "bravoge_wordmark.png", optimize=True)
    print("wrote bravoge_wordmark.png", word.size)


if __name__ == "__main__":
    main()
