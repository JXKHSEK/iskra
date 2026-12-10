"""Generate the Iskra app icon (PNG + Windows ICO + Android mipmaps).

No external assets: everything is drawn with Pillow, so the icon is
reproducible on any machine.

Usage:
    python tools/make_icon.py
"""

from __future__ import annotations

import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

try:
    import numpy as np
except ImportError:  # pragma: no cover - Pillow-only fallback is slower
    np = None

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICON_DIR = os.path.join(ROOT, "assets", "icon")
ANDROID_RES = os.path.join(ROOT, "android", "app", "src", "main", "res")

S = 2048          # supersampled canvas
BASE = 1024       # final master size


def _u(value: float) -> float:
    """Scale a 1024-based coordinate to the supersampled canvas."""
    return value * S / BASE


def linear_gradient(size: int, stops: list[tuple[float, tuple[int, int, int]]]) -> Image.Image:
    """Vertical RGB gradient from (position, color) stops."""
    column = Image.new("RGB", (1, size))
    pixels = column.load()
    for y in range(size):
        t = y / max(1, size - 1)
        if t <= stops[0][0]:
            pixels[0, y] = stops[0][1]
            continue
        if t >= stops[-1][0]:
            pixels[0, y] = stops[-1][1]
            continue
        for i in range(len(stops) - 1):
            p0, c0 = stops[i]
            p1, c1 = stops[i + 1]
            if p0 <= t <= p1:
                k = 0.0 if p1 == p0 else (t - p0) / (p1 - p0)
                pixels[0, y] = tuple(round(c0[j] + (c1[j] - c0[j]) * k) for j in range(3))
                break
    return column.resize((size, size), Image.NEAREST)


def background(size: int) -> Image.Image:
    """Deep navy-to-violet gradient with a warm glow behind the spark."""
    if np is not None:
        y = np.linspace(0.0, 1.0, size)[:, None]
        top = np.array([16, 21, 58], dtype=np.float64)
        bottom = np.array([54, 20, 96], dtype=np.float64)
        field = top * (1.0 - y) + bottom * y  # (size, 1, 3)

        yy, xx = np.mgrid[0:size, 0:size].astype(np.float64)
        cx, cy = size * 0.5, size * 0.46
        dist = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2) / (size * 0.58)
        glow = np.clip(1.0 - dist, 0.0, 1.0) ** 2.2
        field = field + glow[..., None] * np.array([92.0, 46.0, 6.0])

        d2 = np.sqrt((xx - size * 0.14) ** 2 + (yy - size * 0.12) ** 2) / (size * 0.55)
        cool = np.clip(1.0 - d2, 0.0, 1.0) ** 2.0
        field = field + cool[..., None] * np.array([8.0, 14.0, 34.0])

        arr = np.clip(field, 0, 255).astype(np.uint8)
        return Image.fromarray(arr, "RGB")
    return linear_gradient(size, [(0.0, (16, 21, 58)), (1.0, (54, 20, 96))])


def rounded_mask(size: int, radius: float, margin: float) -> Image.Image:
    mask = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(mask)
    draw.rounded_rectangle(
        (margin, margin, size - margin, size - margin),
        radius=radius,
        fill=255,
    )
    return mask


def circle_mask(size: int, margin: float) -> Image.Image:
    mask = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(mask)
    draw.ellipse((margin, margin, size - margin, size - margin), fill=255)
    return mask


def spark_points(cx: float, cy: float, radius: float, waist: float = 0.095,
                 y_scale: float = 1.14, steps_per_arm: int = 240) -> list[tuple[float, float]]:
    """A four-point spark with sharp tips and concave Bezier sides."""
    tips = [
        (cx, cy - radius * y_scale),
        (cx + radius, cy),
        (cx, cy + radius * y_scale),
        (cx - radius, cy),
    ]
    control = [
        (cx + radius * waist, cy - radius * waist * y_scale),
        (cx + radius * waist, cy + radius * waist * y_scale),
        (cx - radius * waist, cy + radius * waist * y_scale),
        (cx - radius * waist, cy - radius * waist * y_scale),
    ]
    points: list[tuple[float, float]] = []
    for i in range(4):
        x0, y0 = tips[i]
        x1, y1 = tips[(i + 1) % 4]
        xc, yc = control[i]
        for step in range(steps_per_arm):
            t = step / steps_per_arm
            inv = 1.0 - t
            points.append((
                inv * inv * x0 + 2.0 * inv * t * xc + t * t * x1,
                inv * inv * y0 + 2.0 * inv * t * yc + t * t * y1,
            ))
    return points


def star_mask(size: int, cx: float, cy: float, radius: float,
              waist: float = 0.095, y_scale: float = 1.14) -> Image.Image:
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).polygon(
        spark_points(cx, cy, radius, waist, y_scale), fill=255
    )
    return mask


def radial_mask(size: int, cx: float, cy: float, radius: float, power: float = 2.0) -> Image.Image:
    if np is not None:
        yy, xx = np.mgrid[0:size, 0:size].astype(np.float64)
        dist = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2) / radius
        alpha = np.clip(1.0 - dist, 0.0, 1.0) ** power
        return Image.fromarray((alpha * 255).astype(np.uint8), "L")
    mask = Image.new("L", (size, size), 0)
    steps = 128
    for i in range(steps, 0, -1):
        t = i / steps
        rr = radius * t
        value = int(255 * (1.0 - t) ** power)
        ImageDraw.Draw(mask).ellipse((cx - rr, cy - rr, cx + rr, cy + rr), fill=value)
    return mask


def color_layer(size: int, color: tuple[int, int, int], alpha: Image.Image) -> Image.Image:
    layer = Image.new("RGBA", (size, size), color + (0,))
    layer.putalpha(alpha)
    return layer


def build(mask: Image.Image) -> Image.Image:
    size = S
    cx, cy = size * 0.5, size * 0.475
    radius = size * 0.315

    art = background(size).convert("RGBA")

    # --- spark geometry -------------------------------------------------
    main = spark_points(cx, cy, radius)

    # Wide atmospheric glow behind the spark.
    wide = Image.new("L", (size, size), 0)
    ImageDraw.Draw(wide).polygon(main, fill=255)
    wide = wide.filter(ImageFilter.GaussianBlur(size * 0.040))
    wide = wide.point(lambda v: int(v * 0.42))
    art.alpha_composite(color_layer(size, (255, 146, 40), wide))

    # Tighter hot glow.
    tight = Image.new("L", (size, size), 0)
    ImageDraw.Draw(tight).polygon(main, fill=255)
    tight = tight.filter(ImageFilter.GaussianBlur(size * 0.012))
    tight = tight.point(lambda v: int(v * 0.85))
    art.alpha_composite(color_layer(size, (255, 174, 66), tight))

    # --- spark body -----------------------------------------------------
    body_mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(body_mask).polygon(main, fill=255)

    fill = linear_gradient(
        size,
        [
            (0.20, (255, 252, 224)),
            (0.48, (255, 196, 74)),
            (0.78, (255, 118, 20)),
            (1.00, (255, 78, 0)),
        ],
    )
    body = fill.convert("RGBA")
    body.putalpha(body_mask)
    art.alpha_composite(body)

    # White-hot core, clipped to the spark silhouette.
    core = radial_mask(size, cx, cy, size * 0.115, power=1.9)
    core = ImageChops.multiply(core, body_mask).point(lambda v: int(v * 0.82))
    art.alpha_composite(color_layer(size, (255, 255, 246), core))

    # A soft highlight on the upper tip.
    shine = radial_mask(size, cx, cy - size * 0.16, size * 0.085, power=2.0)
    shine = ImageChops.multiply(shine, body_mask).point(lambda v: int(v * 0.55))
    art.alpha_composite(color_layer(size, (255, 255, 255), shine))

    # --- secondary spark ------------------------------------------------
    sx, sy = size * 0.735, size * 0.285
    small = spark_points(sx, sy, size * 0.075, waist=0.08, y_scale=1.1)
    small_glow = Image.new("L", (size, size), 0)
    ImageDraw.Draw(small_glow).polygon(small, fill=255)
    small_glow = small_glow.filter(ImageFilter.GaussianBlur(size * 0.014))
    art.alpha_composite(color_layer(size, (255, 205, 120), small_glow.point(lambda v: int(v * 0.75))))

    small_mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(small_mask).polygon(small, fill=255)
    small_body = Image.new("RGBA", (size, size), (255, 246, 214, 0))
    small_body.putalpha(small_mask)
    art.alpha_composite(small_body)

    # --- rim light ------------------------------------------------------
    edge = ImageChops.subtract(mask.filter(ImageFilter.GaussianBlur(2)), mask)
    edge = edge.point(lambda v: int(v * 0.55))
    art.alpha_composite(color_layer(size, (255, 255, 255), edge))

    # Clip everything to the icon silhouette.
    art.putalpha(ImageChops.multiply(art.getchannel("A"), mask))
    return art


def save_png(image: Image.Image, path: str, size: int) -> None:
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image.resize((size, size), Image.LANCZOS).save(path, "PNG", optimize=True)
    print("  ", os.path.relpath(path, ROOT), size)


def main() -> None:
    square = build(rounded_mask(S, _u(210), _u(58)))
    circle = build(circle_mask(S, _u(44)))

    master = square.resize((BASE, BASE), Image.LANCZOS)
    os.makedirs(ICON_DIR, exist_ok=True)

    master_path = os.path.join(ICON_DIR, "iskra_icon.png")
    master.save(master_path, "PNG", optimize=True)
    print("  ", os.path.relpath(master_path, ROOT), BASE)

    save_png(square, os.path.join(ICON_DIR, "iskra_icon_512.png"), 512)
    save_png(square, os.path.join(ICON_DIR, "iskra_icon_256.png"), 256)

    ico_path = os.path.join(ICON_DIR, "iskra.ico")
    master.save(
        ico_path,
        format="ICO",
        sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
    )
    print("  ", os.path.relpath(ico_path, ROOT), "multi-size ICO")

    densities = {
        "mdpi": 48,
        "hdpi": 72,
        "xhdpi": 96,
        "xxhdpi": 144,
        "xxxhdpi": 192,
    }
    for density, px in densities.items():
        folder = os.path.join(ANDROID_RES, f"mipmap-{density}")
        save_png(square, os.path.join(folder, "ic_launcher.png"), px)
        save_png(circle, os.path.join(folder, "ic_launcher_round.png"), px)

    print("Icon generated.")


if __name__ == "__main__":
    main()
