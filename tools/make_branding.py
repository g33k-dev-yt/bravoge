"""Draws the Bravo ecosystem brand family from code.

Family: pixel-art on a 64x64 master grid, flat palette, no anti-aliasing.
  Bravo      - the R36S handheld console (landscape): shoulder buttons, body,
               screen with the lime/cream "B" and a few pixel stars, D-pad,
               four face buttons, start/select pills and speaker slots.
  BravoGE    - a desktop code-editor window: title bar with three window
               buttons, line-number gutter, the "B" with a pink caret and a
               small pink dot, coloured code lines and a small pixel gear.
  Easy-Code  - an editor tab over a code file: the "E" letterform in lime and
               cream, a pink text caret and coloured code lines.

Outputs (in this repository):
  logos/<app>_logo.png        256x256 master icon
  logos/<app>_logo_16.png     16x16 simplified icon
  logos/<app>_logo_32.png     32x32 simplified icon
  logos/<app>_logo_64.png     64x64 master grid
  logos/<app>_wordmark.png    wordmark in the shared 3x5 glyph grid + pink baseline
  logos/<app>.ico             Windows icon: 16, 24, 32, 48, 64, 128, 256

Run from the repository root:  python Source/tools/make_branding.py
For BravoGE the script also refreshes assets/branding/ and assets/easycode/;
for Bravo it refreshes assets/branding/.
"""

from __future__ import annotations

import pathlib
import shutil

from PIL import Image

# --------------------------------------------------------------------- palette
BG = (0x17, 0x1A, 0x21)
SCREEN = (0x0E, 0x10, 0x16)
PANEL = (0x22, 0x26, 0x31)
RAISED = (0x2B, 0x30, 0x40)
BORDER = (0x3C, 0x43, 0x56)
CREAM = (0xF1, 0xEB, 0xDD)
CREAM_D = (0xC9, 0xBF, 0xA6)
LIME = (0xB7, 0xF3, 0x4C)
LIME_D = (0x7F, 0xAE, 0x2E)
PINK = (0xFF, 0x5C, 0x8D)
PINK_D = (0xC2, 0x3E, 0x68)
WARM = (0xF2, 0xB6, 0x6D)
WARM_D = (0xB9, 0x82, 0x45)
MUTED = (0xA7, 0xAD, 0xBA)

PALETTE = {
    ".": (0, 0, 0, 0),
    "S": SCREEN + (255,),
    "D": BG + (255,),
    "P": PANEL + (255,),
    "R": RAISED + (255,),
    "B": BORDER + (255,),
    "C": CREAM + (255,),
    "c": CREAM_D + (255,),
    "L": LIME + (255,),
    "l": LIME_D + (255,),
    "K": PINK + (255,),
    "k": PINK_D + (255,),
    "W": WARM + (255,),
    "w": WARM_D + (255,),
    "M": MUTED + (255,),
}

GRID = 64

# 3x5 glyph grid used by every letterform in the family.
GLYPHS = {
    "A": ["010", "101", "111", "101", "101"],
    "B": ["111", "101", "110", "101", "111"],
    "C": ["111", "100", "100", "100", "111"],
    "D": ["110", "101", "101", "101", "110"],
    "E": ["111", "100", "110", "100", "111"],
    "F": ["111", "100", "110", "100", "100"],
    "G": ["111", "100", "101", "101", "111"],
    "H": ["101", "101", "111", "101", "101"],
    "I": ["111", "010", "010", "010", "111"],
    "J": ["001", "001", "001", "101", "111"],
    "K": ["101", "101", "110", "101", "101"],
    "L": ["100", "100", "100", "100", "111"],
    "M": ["101", "111", "111", "101", "101"],
    "N": ["110", "101", "101", "101", "101"],
    "O": ["111", "101", "101", "101", "111"],
    "P": ["111", "101", "111", "100", "100"],
    "Q": ["111", "101", "101", "111", "001"],
    "R": ["111", "101", "110", "101", "101"],
    "S": ["111", "100", "111", "001", "111"],
    "T": ["111", "010", "010", "010", "010"],
    "U": ["101", "101", "101", "101", "111"],
    "V": ["101", "101", "101", "101", "010"],
    "W": ["101", "101", "111", "111", "101"],
    "X": ["101", "101", "010", "101", "101"],
    "Y": ["101", "101", "010", "010", "010"],
    "Z": ["111", "001", "010", "100", "111"],
    "-": ["000", "000", "111", "000", "000"],
}


# ------------------------------------------------------------- grid helpers
def new_grid() -> list[list[str]]:
    return [["." for _ in range(GRID)] for _ in range(GRID)]


def rect(g: list[list[str]], x: int, y: int, w: int, h: int, ch: str) -> None:
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            if 0 <= xx < GRID and 0 <= yy < GRID:
                g[yy][xx] = ch


def clear_rect(g: list[list[str]], x: int, y: int, w: int, h: int) -> None:
    rect(g, x, y, w, h, ".")


def clear_corner(g: list[list[str]], x: int, y: int, w: int, h: int, n: int) -> None:
    """Removes an n-step stair triangle from the top-right corner of a rect."""
    for i in range(n):
        for j in range(n - i):
            g[y + i][x + w - 1 - j] = "."


def notch_rect(g: list[list[str]], x: int, y: int, w: int, h: int, ch: str, n: int = 2) -> None:
    """Rectangle with pixel-rounded (chamfered) corners."""
    rect(g, x + n, y, w - 2 * n, n, ch)
    rect(g, x, y + n, w, h - 2 * n, ch)
    rect(g, x + n, y + h - n, w - 2 * n, n, ch)


def glyph(g: list[list[str]], text: str, x: int, y: int, scale: int, spine: str,
          bowl: str) -> None:
    """Draws text in the 3x5 grid; column 0 (the left spine) uses `spine`."""
    for i, ch in enumerate(text):
        rows = GLYPHS[ch]
        ox = x + i * 4 * scale
        for ry, row in enumerate(rows):
            for rx, cell in enumerate(row):
                if cell == "1":
                    rect(g, ox + rx * scale, y + ry * scale, scale, scale,
                         spine if rx == 0 else bowl)


def to_image(g: list[list[str]]) -> Image.Image:
    img = Image.new("RGBA", (GRID, GRID), (0, 0, 0, 0))
    px = img.load()
    for y in range(GRID):
        for x in range(GRID):
            px[x, y] = PALETTE[g[y][x]]
    return img


# ------------------------------------------------------------------ Bravo icon
def bravo_grid() -> list[list[str]]:
    """The R36S handheld in landscape: Bravo's primary platform."""
    g = new_grid()

    # Shoulder buttons peeking out above the body.
    rect(g, 8, 8, 14, 7, "L")
    rect(g, 8, 13, 14, 2, "l")
    rect(g, 42, 8, 14, 7, "K")
    rect(g, 42, 13, 14, 2, "k")

    # Body: outline + fill with chamfered corners.
    notch_rect(g, 1, 12, 62, 40, "B", 4)
    notch_rect(g, 3, 14, 58, 36, "P", 3)
    # Top highlight and bottom shade edges.
    rect(g, 9, 14, 46, 1, "R")
    rect(g, 9, 49, 46, 1, "R")

    # Screen bezel and glass.
    notch_rect(g, 17, 17, 30, 25, "B", 1)
    rect(g, 19, 19, 26, 21, "S")
    # Pixel stars on the dark screen.
    for sx, sy, sc in ((21, 21, "M"), (42, 22, "W"), (22, 37, "W"),
                       (41, 37, "M"), (39, 21, "M")):
        g[sy][sx] = sc
    # The "B" on the screen: 3x5 glyph at 3x, lime spine, cream bowls.
    glyph(g, "B", 27, 22, 3, "L", "C")

    # D-pad: cream cross with a shaded bottom/right edge.
    rect(g, 5, 31, 11, 5, "C")
    rect(g, 8, 28, 5, 11, "C")
    rect(g, 5, 35, 11, 1, "c")
    rect(g, 12, 28, 1, 11, "c")

    # Four face buttons in a diamond.
    for bx, by, ch, shade in ((51, 25, "C", "c"), (51, 36, "W", "w"),
                              (45, 31, "L", "l"), (57, 31, "K", "k")):
        rect(g, bx, by, 4, 4, ch)
        rect(g, bx, by + 3, 4, 1, shade)

    # Start / select pills below the screen.
    rect(g, 21, 44, 6, 2, "C")
    rect(g, 33, 44, 6, 2, "C")

    # Speaker slots bottom right.
    for sx in (48, 52, 56):
        rect(g, sx, 43, 2, 5, "S")
    return g


# ---------------------------------------------------------------- BravoGE icon
def bravoge_grid() -> list[list[str]]:
    """A desktop code-editor window with the B, a pink caret and a gear."""
    g = new_grid()

    # Window frame and body.
    notch_rect(g, 2, 5, 60, 54, "B", 3)
    notch_rect(g, 4, 7, 56, 50, "P", 2)
    rect(g, 6, 7, 52, 2, "R")
    rect(g, 4, 9, 56, 7, "R")  # title bar y 7..15
    # Three window buttons.
    rect(g, 8, 10, 3, 3, "K")
    rect(g, 13, 10, 3, 3, "W")
    rect(g, 18, 10, 3, 3, "L")

    # Content area, gutter and line-number ticks.
    rect(g, 4, 16, 56, 39, "D")
    rect(g, 4, 16, 12, 39, "P")
    for ty in (21, 27, 33, 39, 45, 51):
        rect(g, 8, ty, 4, 2, "B")
    rect(g, 16, 16, 1, 39, "B")

    # The "B" with lime spine and cream bowls, 3x5 at 4x (12x20).
    glyph(g, "B", 20, 20, 4, "L", "C")
    # Pink text caret and a small pink dot (the ".es" accent).
    rect(g, 34, 19, 3, 22, "K")
    rect(g, 39, 38, 3, 3, "K")

    # Coloured code lines.
    rect(g, 20, 43, 14, 3, "L")
    rect(g, 37, 43, 6, 3, "W")
    rect(g, 22, 47, 9, 3, "K")
    rect(g, 34, 47, 9, 3, "C")
    rect(g, 20, 51, 10, 3, "W")
    rect(g, 33, 51, 11, 3, "L")

    # Small pixel gear, bottom right: ring with four teeth and a dark hub.
    cx, cy = 50, 48
    for dy in range(-6, 7):
        for dx in range(-6, 7):
            dist2 = dx * dx + dy * dy
            ring = 6.5 <= dist2 <= 20.5
            tooth = (abs(dx) <= 1 and 3 <= abs(dy) <= 6) or (abs(dy) <= 1 and 3 <= abs(dx) <= 6)
            if ring or tooth:
                ch = "w" if dx + dy > 2 else "W"
                g[cy + dy][cx + dx] = ch
            elif dist2 < 5:
                g[cy + dy][cx + dx] = "D"

    # Status strip along the bottom of the window.
    rect(g, 6, 55, 52, 1, "R")
    return g


# --------------------------------------------------------------- Easy-Code icon
def easycode_grid() -> list[list[str]]:
    """An editor tab over a code file with the E letterform and a pink caret."""
    g = new_grid()

    # Editor tab sitting on top of the file card.
    notch_rect(g, 9, 2, 30, 9, "B", 1)
    rect(g, 11, 3, 26, 6, "R")
    rect(g, 14, 5, 3, 3, "L")
    rect(g, 19, 5, 14, 2, "c")

    # File card.
    notch_rect(g, 6, 8, 52, 54, "B", 2)
    notch_rect(g, 8, 10, 48, 50, "D", 2)
    # Chamfered top-right page corner.
    clear_corner(g, 38, 8, 20, 20, 8)
    for i in range(8):
        g[8 + i][55 - i] = "B"

    # "E" letterform: 3x5 glyph at 5x (15x25), lime spine and cream bars.
    glyph(g, "E", 15, 15, 5, "L", "C")
    # Pink caret and a small pink dot.
    rect(g, 33, 14, 3, 27, "K")
    rect(g, 39, 38, 3, 3, "K")

    # Coloured code lines.
    rect(g, 15, 45, 18, 3, "L")
    rect(g, 36, 45, 13, 3, "W")
    rect(g, 18, 50, 12, 3, "K")
    rect(g, 33, 50, 15, 3, "C")
    rect(g, 15, 55, 13, 2, "W")
    rect(g, 31, 55, 17, 2, "M")
    return g


# ------------------------------------------------------------------- wordmark
def wordmark(parts: list[tuple[str, str]], scale: int = 8, pad: int = 8) -> Image.Image:
    """parts: [(text, colour key), ...] with 'L' lime and 'C' cream."""
    text = "".join(t for t, _ in parts)
    w = pad * 2 + (len(text) * 4 - 1) * scale
    h = pad * 2 + 5 * scale + 8
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()

    def put(x: int, y: int, rgba: tuple[int, int, int, int]) -> None:
        if 0 <= x < w and 0 <= y < h:
            px[x, y] = rgba

    col = pad
    for chunk, key in parts:
        rgba = PALETTE[key]
        for ch in chunk:
            rows = GLYPHS[ch]
            for ry, row in enumerate(rows):
                for rx, cell in enumerate(row):
                    if cell == "1":
                        for dy in range(scale):
                            for dx in range(scale):
                                put(col + rx * scale + dx, pad + ry * scale + dy, rgba)
            col += 4 * scale
    # Pink baseline under the whole word.
    by = pad + 5 * scale + 4
    for x in range(pad, w - pad):
        for dy in range(4):
            put(x, by + dy, PALETTE["K"])
    return img


# ------------------------------------------------------------------ rendering
def upscale(img: Image.Image, factor: int) -> Image.Image:
    return img.resize((img.width * factor, img.height * factor), Image.NEAREST)


def small(img: Image.Image, size: int) -> Image.Image:
    return img.resize((size, size), Image.NEAREST)


def save_ico(master: Image.Image, path: pathlib.Path) -> None:
    sizes = [16, 24, 32, 48, 64, 128, 256]
    frames = [master] + [small(master, s) for s in sizes if s != 256]
    master.save(path, format="ICO", sizes=[(s, s) for s in sizes], append_images=frames[1:])


def build_app(name: str, grid: list[list[str]], parts: list[tuple[str, str]],
              logos_dir: pathlib.Path) -> dict[str, pathlib.Path]:
    master64 = to_image(grid)
    master = upscale(master64, 4)
    out: dict[str, pathlib.Path] = {}
    out["logo"] = logos_dir / f"{name}_logo.png"
    master.save(out["logo"])
    for size in (16, 32, 64):
        p = logos_dir / f"{name}_logo_{size}.png"
        small(master, size).save(p)
        out[f"logo_{size}"] = p
    out["wordmark"] = logos_dir / f"{name}_wordmark.png"
    wordmark(parts).save(out["wordmark"])
    out["ico"] = logos_dir / f"{name}.ico"
    save_ico(master, out["ico"])
    return out


def main() -> None:
    root = pathlib.Path(__file__).resolve().parents[1]  # the Source folder
    logos_dir = root / "logos"
    logos_dir.mkdir(parents=True, exist_ok=True)

    bravo = build_app("bravo", bravo_grid(), [("BRAVO", "L")], logos_dir)
    bravoge = build_app("bravoge", bravoge_grid(),
                        [("BRAVO", "L"), ("GE", "C")], logos_dir)
    easycode = build_app("easycode", easycode_grid(),
                         [("EASY", "L"), ("-CODE", "C")], logos_dir)
    print(f"logos written to {logos_dir}")

    # Copy into the application asset folders of this repository.
    if (root / "src" / "bravoge").exists():
        brand = root / "assets" / "branding"
        brand.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(bravoge["logo"], brand / "logo.png")
        shutil.copyfile(bravoge["ico"], brand / "logo.ico")
        shutil.copyfile(bravoge["wordmark"], brand / "bravoge_wordmark.png")
        easy = root / "assets" / "easycode"
        easy.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(easycode["logo"], easy / "logo.png")
        shutil.copyfile(easycode["wordmark"], easy / "easycode_wordmark.png")
        shutil.copyfile(easycode["ico"], easy / "easycode.ico")
        print(f"asset copies refreshed in {brand} and {easy}")
    elif (root / "src" / "bravo_app").exists():
        brand = root / "assets" / "branding"
        brand.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(bravo["logo"], brand / "bravo_logo.png")
        # The launcher header loads bravo_text_logo.png: keep that name for
        # the wordmark and the new square icon as bravo_logo.png.
        shutil.copyfile(bravo["wordmark"], brand / "bravo_text_logo.png")
        shutil.copyfile(bravo["ico"], brand / "bravo.ico")
        shutil.copyfile(bravo["logo_64"], brand / "bravo_logo_64.png")
        print(f"asset copies refreshed in {brand}")
    else:
        print("asset folders not refreshed (run from a Bravo or BravoGE Source folder)")


if __name__ == "__main__":
    main()
