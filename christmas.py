"""Runs christmas.c frame by frame, adds the hook, the wish and the code panel."""
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "_engine"))
import numpy as np                                            # noqa: E402
from PIL import Image, ImageDraw, ImageFont                   # noqa: E402
from studio import FONTS, VIEW_H, W, ease, glow, run          # noqa: E402

SOURCE, PROGRAM = HERE / "christmas.c", HERE / "christmas"


def build():
    if PROGRAM.exists() and PROGRAM.stat().st_mtime > SOURCE.stat().st_mtime:
        return
    base = ["cc", "-O3", "-ffast-math", str(SOURCE), "-o", str(PROGRAM),
            "-lm"]
    for extra in (["-fopenmp", "-march=native"], ["-fopenmp"],
                  ["-mcpu=native"], []):        # Linux, then plain macOS
        if subprocess.run(base + extra, capture_output=True).returncode == 0:
            return
    sys.exit("Could not compile christmas.c")


build()
ENGINE = subprocess.Popen([str(PROGRAM)], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE)
FONT = ImageFont.truetype(FONTS / "JetBrainsMono-Bold.ttf", 64)


def hook(img, t):
    """'I coded a black hole.' for the first seconds."""
    a = ease(t, 0.2, 0.7) * (1 - ease(t, 3.2, 3.9))
    if a <= 0:
        return img
    layer = Image.new("L", (W, 140))
    ImageDraw.Draw(layer).text((W / 2, 70), "I coded a Christmas tree.",
                               255, FONT, anchor="mm")
    m = np.asarray(layer, np.float32)[..., None] / 255 * a
    top = img[150:290].astype(np.float32)
    img[150:290] = np.clip(top * (1 - m) + 255 * m, 0, 255).astype(np.uint8)
    return img


SCRIPT = ImageFont.truetype(FONTS / "GreatVibes-Regular.ttf", 150)
WISH = Image.new("L", (W, 220))
ImageDraw.Draw(WISH).text((W / 2, 110), "Merry Christmas", 255, SCRIPT,
                          anchor="mm")
WISH = np.asarray(WISH, np.float32) / 255
GOLD = np.array([255, 205, 120], np.float32)


def wish(img, t):
    """'Merry Christmas' writes itself in gold at the end."""
    if t < 11.8:
        return img
    x = np.arange(W)[None, :]
    edge = 60 + (W - 120) * ease(t, 11.8, 13.8)
    reveal = np.clip((edge - x) / 40, 0, 1)
    shimmer = 0.85 + 0.15 * np.sin(x * 0.03 - t * 6)
    m = (WISH * reveal * shimmer)[..., None]
    spot = img[930:1150].astype(np.float32)
    img[930:1150] = np.clip(spot * (1 - m) + GOLD * m, 0, 255).astype(np.uint8)
    return img


yy, xx = np.mgrid[0:VIEW_H, 0:W]
VIGNETTE = np.clip(1.15 - 0.55 * np.hypot((xx - W / 2) / W,
                                          (yy - VIEW_H * 0.45) / VIEW_H),
                   0, 1)[..., None].astype(np.float32)


def frame(t):
    ENGINE.stdin.write(f"{t}\n".encode())
    ENGINE.stdin.flush()
    raw = ENGINE.stdout.read(W * VIEW_H * 3)
    img = np.frombuffer(raw, np.uint8).reshape(VIEW_H, W, 3).copy()
    img = glow(glow(img, 0.4, 3), 0.45, 14)
    img = (img * VIGNETTE).astype(np.uint8)
    return hook(wish(img, t), t)


if __name__ == "__main__":
    run(frame, 16, SOURCE, first="/* ---------- every light")
