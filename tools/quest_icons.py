"""The headset controllers' button prompts, drawn here: the dark round face buttons with a thin
light letter, the thumbsticks, the triggers and the grips. No artwork of anyone's is used, and no
font: the letters are strokes. tools/make_prompt_glyphs.py scales them like the icons in
prompt_icons/.

draw(key) gives the icon, SIZE square; symbol(key) its letter alone, as coverage.
"""
import math

import numpy as np
from PIL import Image

SIZE = 512
FACE_TOP = (62, 64, 70)      # the button's face, lit from above
FACE_BOTTOM = (18, 19, 22)
RIM = (150, 156, 166)        # its edge, light enough to stand out on the game's dark boxes
INK = (238, 241, 246)
WELL = (9, 10, 12)           # round the stick

FACE_LETTERS = {"a": "A", "b": "B", "x": "X", "y": "Y", "menu": "menu"}
WAYS = {"up": 0, "right": 90, "down": 180, "left": 270}

_Y, _X = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
# -1..1 across the icon, y up.
PX = (_X + 0.5) / SIZE * 2 - 1
PY = 1 - (_Y + 0.5) / SIZE * 2
TEXEL = 2.0 / SIZE


def segment(x0, y0, x1, y1, px=None, py=None):
    px = PX if px is None else px
    py = PY if py is None else py
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((px - x0) * dx + (py - y0) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
    return np.hypot(px - x0 - t * dx, py - y0 - t * dy)


def bow(cx, cy, r):
    """The right half of a circle."""
    d = np.abs(np.hypot(PX - cx, PY - cy) - r)
    ends = np.minimum(np.hypot(PX - cx, PY - cy - r), np.hypot(PX - cx, PY - cy + r))
    return np.where(PX >= cx, d, ends)


def box(cx, cy, hw, hh, r, px=None, py=None):
    """A rounded box: distance to its outline, negative inside."""
    px = PX if px is None else px
    py = PY if py is None else py
    qx, qy = np.abs(px - cx) - hw + r, np.abs(py - cy) - hh + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def cover(d):
    """A distance to an outline as coverage, a texel soft."""
    return np.clip(0.5 - d / TEXEL, 0, 1)


def letter(name, cx=0.0, cy=0.0, h=0.82, pen=0.115):
    """A letter's strokes as coverage: `h` tall, `pen` thick."""
    s = h / 2
    def line(x0, y0, x1, y1):
        return segment(cx + x0 * s, cy + y0 * s, cx + x1 * s, cy + y1 * s)
    if name == "A":
        d = np.minimum.reduce([line(-0.78, -1, 0, 1), line(0.78, -1, 0, 1), line(-0.52, -0.33, 0.52, -0.33)])
    elif name == "B":
        r1, r2 = 0.475 * s, 0.525 * s
        d = np.minimum.reduce([
            line(-0.62, -1, -0.62, 1), line(-0.62, 1, 0.08, 1), line(-0.62, 0.05, 0.14, 0.05),
            line(-0.62, -1, 0.14, -1),
            bow(cx + 0.08 * s, cy + 1 * s - r1, r1), bow(cx + 0.14 * s, cy - 1 * s + r2, r2)])
    elif name == "X":
        d = np.minimum(line(-0.74, -1, 0.74, 1), line(-0.74, 1, 0.74, -1))
    elif name == "Y":
        d = np.minimum.reduce([line(-0.76, 1, 0, 0.02), line(0.76, 1, 0, 0.02), line(0, 0.02, 0, -1)])
    elif name == "L":
        d = np.minimum(line(-0.5, 1, -0.5, -1), line(-0.5, -1, 0.6, -1))
    elif name == "R":
        r = 0.5 * s
        d = np.minimum.reduce([line(-0.6, -1, -0.6, 1), line(-0.6, 1, 0.1, 1), line(-0.6, 0.0, 0.1, 0.0),
                               bow(cx + 0.1 * s, cy + 0.5 * s, r), line(0.05, 0.0, 0.66, -1)])
    else:  # menu
        d = np.minimum.reduce([line(-0.72, y, 0.72, y) for y in (0.6, 0.0, -0.6)])
    return cover(d - pen / 2)


class Layers:
    def __init__(self):
        self.rgb = np.zeros((SIZE, SIZE, 3), np.float32)
        self.a = np.zeros((SIZE, SIZE), np.float32)

    def add(self, c, colour):
        """Paints `colour`, a tuple or a picture, over what is there."""
        c = np.clip(c, 0, 1)
        colour = np.broadcast_to(np.asarray(colour, np.float32), (SIZE, SIZE, 3))
        out = c + self.a * (1 - c)
        self.rgb = np.where(out[..., None] > 0,
                            (colour * c[..., None] + self.rgb * (self.a * (1 - c))[..., None]) /
                            np.maximum(out, 1e-6)[..., None], 0)
        self.a = out

    def image(self):
        px = np.dstack([self.rgb, self.a * 255])
        return Image.fromarray((np.clip(px, 0, 255) + 0.5).astype(np.uint8), "RGBA")


def shade(top, bottom, y0=1.0, y1=-1.0):
    t = np.clip((y0 - PY) / (y0 - y1), 0, 1)[..., None]
    return np.asarray(top, np.float32) * (1 - t) + np.asarray(bottom, np.float32) * t


def button(d, rim, art):
    """A dark face inside its light edge; `d` is the shape's distance."""
    art.add(cover(d), RIM)
    art.add(cover(d + rim), shade(FACE_TOP, FACE_BOTTOM))


def trigger_shape(right):
    """The index finger's trigger from the side: broad at the top, narrowing as it leans down."""
    x = PX if right else -PX
    top = 0.90
    # Its height runs from top to -0.9; it narrows and leans down.
    t = np.clip((top - PY) / 1.8, 0, 1)
    left = -0.74 + 0.50 * t ** 1.6
    width = 1.50 - 0.62 * t
    centre = left + width / 2
    return box(0, 0, 1, 0.9, 0.30, (x - centre) / (width / 2), PY) * 0.75


def parts(key):
    """The icon's layers, and its letter's coverage."""
    art = Layers()
    if key in FACE_LETTERS:
        d = np.hypot(PX, PY) - 0.97
        button(d, 0.085, art)
        ink = letter(FACE_LETTERS[key])
        art.add(ink, INK)
        return art, ink
    kind, rest = key.split("_", 1)
    side = rest[0]
    name = side.upper()
    if kind == "stick":
        way = rest[2:]
        cx = cy = 0.0
        if way in WAYS:  # the cap leans that way
            angle = math.radians(WAYS[way])
            cx, cy = 0.13 * math.sin(angle), 0.13 * math.cos(angle)
        d = np.hypot(PX, PY) - 0.97
        art.add(cover(d), RIM)
        art.add(cover(d + 0.07), WELL)
        cap = np.hypot(PX - cx, PY - cy) - 0.64
        art.add(cover(cap), RIM)
        art.add(cover(cap + 0.06), shade(FACE_TOP, FACE_BOTTOM, 0.7, -0.7))
        ink = letter(name, cx, cy, 0.56, 0.115)
        art.add(ink, INK)
        if way in WAYS:
            angle = math.radians(WAYS[way])
            px = PX * math.cos(angle) - PY * math.sin(angle)
            py = PX * math.sin(angle) + PY * math.cos(angle)
            # An arrowhead at the edge, dark round it so it stands clear of the rim and the cap.
            arrow = np.maximum(np.abs(px) * 0.82 + (py - 0.96) * 0.57, 0.70 - py)
            art.add(np.minimum(cover(arrow - 0.075), cover(d)), WELL)
            art.add(cover(arrow), INK)
        elif way == "press":  # two marks closing on the cap from above and below: pushed in
            for y in (0.80, -0.80):
                art.add(cover(box(0, y, 0.26, 0.055, 0.055)), INK)
        return art, ink
    if kind == "trigger":
        d = trigger_shape(side == "r")
        button(d, 0.085, art)
        ink = letter(name, 0.02 if side == "r" else -0.02, 0.10, 0.74, 0.125)
        art.add(ink, INK)
        return art, ink
    # The grip: the long button under the middle finger.
    d = box(0, 0, 0.97, 0.66, 0.42)
    button(d, 0.085, art)
    ink = letter(name, 0, 0, 0.70, 0.12)
    art.add(ink, INK)
    for x in (-1, 1):  # closing on the letter: squeezed
        mark = np.minimum(segment(x * 0.70, 0.17, x * 0.50, 0), segment(x * 0.50, 0, x * 0.70, -0.17))
        art.add(cover(mark - 0.05), INK)
    return art, ink


KEYS = [*FACE_LETTERS,
        *[f"{kind}_{side}" for kind in ("trigger", "grip", "stick") for side in "lr"],
        *[f"stick_{side}_{way}" for side in "lr" for way in (*WAYS, "press")]]


def draw(key):
    return parts(key)[0].image()


def symbol(key):
    return parts(key)[1]


if __name__ == "__main__":  # a sheet of them, to look at
    import sys
    cell = 160
    sheet = Image.new("RGBA", (cell * 8, cell * 6), (24, 58, 92, 255))
    for i, key in enumerate(KEYS):
        for j, size in enumerate((128, 44)):
            icon = draw(key).resize((size, size), Image.LANCZOS)
            sheet.alpha_composite(icon, (i % 8 * cell + 16, (i // 8) * 2 * cell + j * cell + 16))
    sheet.save(sys.argv[1])
