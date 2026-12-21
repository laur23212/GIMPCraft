#!/usr/bin/env python3
"""Regenerate every GIMPCraft icon from gimpcraft-icon-source.jpg.

Run by hand after replacing the source picture; the results are committed, so
building GIMPCraft does not need this script. Requires Pillow and numpy.
"""
import base64
import io
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent

# Geometry of the tile inside the source picture, in pixels.
LEFT, TOP, RIGHT, BOTTOM = 165, 171, 859, 853
RADIUS = 118
BACKGROUND = (11, 23, 37)

HICOLOR_SIZES = [16, 22, 24, 32, 36, 48, 64, 72, 96, 128, 192, 256, 512]
ICO_SIZES = [16, 20, 22, 24, 32, 40, 48, 64, 96, 128, 256]
# Size of the image, for each scale of the installer's top-right picture.
WIZARD_SIZES = {100: 58, 125: 71, 150: 85, 175: 103, 200: 112, 225: 129, 250: 147}


def make_master():
    """Cut the tile out of the white page and make it an exact square."""
    source = Image.open(HERE / "gimpcraft-icon-source.jpg").convert("RGB")
    # Keep away from the edge, where the JPEG mixes the tile with the page.
    inset = 40
    box = (LEFT + inset, TOP + inset, RIGHT - inset, BOTTOM - inset)
    art = np.asarray(source.crop(box)).astype(int)
    # Remove JPEG noise from the flat background.
    noise = np.abs(art - np.array(BACKGROUND)).max(axis=2) <= 6
    art[noise] = BACKGROUND

    side = RIGHT - LEFT
    tile = Image.new("RGB", (side, side), BACKGROUND)
    tile.paste(Image.fromarray(art.astype("uint8")),
               ((side - art.shape[1]) // 2, (side - art.shape[0]) // 2))

    # Draw the rounded corners again, antialiased, instead of keying out white.
    k = 8
    mask = Image.new("L", (side * k, side * k), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, side * k - 1, side * k - 1),
                                           RADIUS * k, fill=255)
    tile.putalpha(mask.resize((side, side), Image.LANCZOS))
    return tile


def resize(master, size):
    """Scale the tile; at small sizes, enlarge the drawing inside it a little."""
    image = master
    if size <= 32:
        margin = round(master.width * 0.06)
        side = master.width - 2 * margin
        image = master.convert("RGB").crop(
            (margin, margin, margin + side, margin + side)).resize(master.size, Image.LANCZOS)
        image.putalpha(master.getchannel("A"))
    # Pillow premultiplies alpha here, so the corners get no pale fringe.
    return image.resize((size, size), Image.LANCZOS)


def png_bytes(image):
    buffer = io.BytesIO()
    image.save(buffer, "PNG", optimize=True)
    return buffer.getvalue()


def dib_bytes(image):
    """32-bit bitmap plus AND mask, as used for the small sizes of an .ico."""
    width, height = image.size
    pixels = np.asarray(image)[::-1]
    header = struct.pack("<IiiHHIIiiII", 40, width, height * 2, 1, 32,
                         0, 0, 0, 0, 0, 0)
    bits = np.packbits(pixels[..., 3] == 0, axis=1)
    padded = np.zeros((height, (width + 31) // 32 * 4), "uint8")
    padded[:, :bits.shape[1]] = bits
    return header + pixels[..., [2, 1, 0, 3]].tobytes() + padded.tobytes()


def write_ico(master, path):
    # Windows wants bitmaps for the small sizes and PNG only for 256.
    images = []
    for size in ICO_SIZES:
        image = resize(master, size)
        images.append(png_bytes(image) if size == 256 else dib_bytes(image))
    offset = 6 + 16 * len(images)
    out = struct.pack("<HHH", 0, 1, len(images))
    for size, data in zip(ICO_SIZES, images):
        out += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32,
                           len(data), offset)
        offset += len(data)
    path.write_bytes(out + b"".join(images))


def main():
    master = make_master()
    for folder in ("hicolor", "windows"):
        (HERE / folder).mkdir(exist_ok=True)

    for size in HICOLOR_SIZES:
        path = HERE / "hicolor" / f"gimp{size}x{size}.png"
        path.write_bytes(png_bytes(resize(master, size)))
    side = master.width
    (HERE / "hicolor" / "gimp.svg").write_text(
        '<svg xmlns="http://www.w3.org/2000/svg" '
        'xmlns:xlink="http://www.w3.org/1999/xlink" '
        f'width="{side}" height="{side}" viewBox="0 0 {side} {side}">'
        f'<image width="{side}" height="{side}" xlink:href="data:image/png;base64,'
        + base64.b64encode(png_bytes(master)).decode() + '"/></svg>\n')

    (HERE / "gimpcraft-logo.png").write_bytes(png_bytes(resize(master, 128)))
    write_ico(master, HERE / "windows" / "gimpcraft.ico")

    for scale, size in WIZARD_SIZES.items():
        logo = resize(master, round(size * 0.71))
        image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        image.paste(logo, ((size - logo.width) // 2, (size - logo.height) // 2))
        image.save(HERE / "windows" / f"wizard.scale-{scale}.bmp")


if __name__ == "__main__":
    main()
