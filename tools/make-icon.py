#!/usr/bin/env python3
"""Renders resources/icon/icon.svg into resources/icon/app.ico.

Each size is rendered from the SVG on its own (not scaled down from one
large image), so small tray sizes stay as sharp as the drawing allows. Run
from the repository root after changing icon.svg, and commit app.ico:

    python3 -m venv /tmp/icon-venv
    /tmp/icon-venv/bin/pip install resvg-py==0.5.0 pillow==13.0.0
    /tmp/icon-venv/bin/python tools/make-icon.py
"""

import io

import resvg_py
from PIL import Image

SOURCE = "resources/icon/icon.svg"
OUTPUT = "resources/icon/app.ico"
# The sizes Windows asks for: the tray and small icons at 100-250% scaling
# (16-40), Explorer's views (48, 64) and the largest (256).
SIZES = [16, 20, 24, 32, 40, 48, 64, 256]


def render(size):
    png = resvg_py.svg_to_bytes(svg_path=SOURCE, width=size, height=size)
    image = Image.open(io.BytesIO(bytes(png))).convert("RGBA")
    if image.size != (size, size):
        raise SystemExit(f"rendered {image.size}, expected {size}x{size}")
    return image


def main():
    images = [render(size) for size in SIZES]
    largest = images[-1]
    largest.save(
        OUTPUT,
        format="ICO",
        sizes=[(size, size) for size in SIZES],
        append_images=images[:-1],
    )
    print(f"{OUTPUT}: {', '.join(str(size) for size in SIZES)} px")


if __name__ == "__main__":
    main()
