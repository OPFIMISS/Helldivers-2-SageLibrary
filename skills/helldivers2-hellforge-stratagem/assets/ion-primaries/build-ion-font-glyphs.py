"""Add two local font glyphs without replacing existing atlas rectangles.

Input is PackageProbe's font-resources/font-atlases export, never a bundled font.
Run PackageProbe build-ion-fonts afterwards to pack the generated resources.
"""
import argparse
import math
import struct
from io import BytesIO
from pathlib import Path

import numpy as np
from fontTools.ttLib import TTFont
from fontTools.pens.boundsPen import BoundsPen
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import distance_transform_edt


GLYPHS = (0x73E5, 0x6C50)
PAIRS = (
    ("e01b1c60bb279a7c", "1a87fa21dafbd90e", "21f2a8dd4f9a80b6.ttf", 0),
    ("fbb35bee675f2295", "f14daed0a7d38271", "ae10e472cf0611d6.rawfont", 64),
)


def distance_glyph(font, cmap, raster, code, scale, oversample):
    glyphs = font.getGlyphSet()
    bounds = BoundsPen(glyphs)
    glyphs[cmap[code]].draw(bounds)
    xmin, ymin, xmax, ymax = bounds.bounds
    width = math.ceil((xmax - xmin) * scale + 8)
    height = math.ceil((ymax - ymin) * scale + 8)
    image = Image.new("L", (width * oversample, height * oversample))
    ImageDraw.Draw(image).text(
        ((4 - xmin * scale) * oversample,
         (height - 4 + ymin * scale) * oversample),
        chr(code), font=raster, fill=255, anchor="ls",
    )
    mask = np.asarray(image) >= 128
    signed = (distance_transform_edt(mask) - distance_transform_edt(~mask)) / oversample
    # The native shader accepts the median RGB distance; identical channels are a
    # scalar SDF, with the same 8-pixel range as the existing MSDF atlas.
    sampled = signed[oversample // 2::oversample, oversample // 2::oversample]
    sdf = np.clip(np.rint(127.5 + sampled * (255 / 8)), 0, 255).astype(np.uint8)
    rgba = np.repeat(sdf[:, :, None], 4, axis=2)
    advance = font["hmtx"][cmap[code]][0] * scale
    return rgba, (width, height, xmin * scale - 4,
                  -height - 4 - ymin * scale, advance)


def reserve(occupied, width, height):
    for y in range(occupied.shape[0] - height - 1, 0, -1):
        columns = np.any(occupied[y - 1:y + height + 1], axis=0)
        blocked = np.convolve(columns.astype(np.int16), np.ones(width + 2, np.int16), "valid")
        free = np.flatnonzero(blocked == 0)
        if free.size:
            x = int(free[0]) + 1
            occupied[y - 1:y + height + 1, x - 1:x + width + 1] = True
            return x, y
    raise ValueError("No free atlas rectangle; refusing to overwrite an existing glyph")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("exports", type=Path)
    args = parser.parse_args()
    root = args.exports
    output = root / "patched"
    output.mkdir(exist_ok=True)
    previews = []
    for font_id, texture_id, font_file, font_start in PAIRS:
        font_bytes = (root / font_file).read_bytes()[font_start:]
        font = TTFont(BytesIO(font_bytes))
        cmap = font.getBestCmap()
        original = (root / (font_id + ".font")).read_bytes()
        count, char_offset, kern_offset = struct.unpack_from("<II4xI", original, 0x44)
        assert char_offset == 88 and kern_offset == 88 + 32 * count == len(original)
        chars = list(struct.unpack_from(f"<{count}I", original, char_offset))
        assert not any(c in chars for c in GLYPHS)
        records = [struct.unpack_from("<7f", original, 88 + count * 4 + i * 28)
                   for i in range(count)]
        main_bytes = (root / (texture_id + ".texture")).read_bytes()
        height, width = struct.unpack_from("<II", main_bytes, 0xC0 + 12)
        assert struct.unpack_from("<I", main_bytes, 0xC0 + 128)[0] == 28
        assert struct.unpack_from("<2f", original, 0x14) == (1 / width, struct.unpack("<f", struct.pack("<f", 1 / height))[0])
        gpu = (root / (texture_id + ".texture.gpu")).read_bytes()
        pixels = np.frombuffer(gpu[:width * height * 4], np.uint8).reshape(height, width, 4).copy()
        occupied = np.zeros((height, width), dtype=bool)
        for x, y, w, h, *_ in records:
            x, y, w, h = map(int, (x, y, w, h))
            occupied[max(0, y - 1):min(height, y + h + 1), max(0, x - 1):min(width, x + w + 1)] = True
        original_occupied = occupied.copy()
        size = struct.unpack_from("<f", original, 8)[0]
        scale = size / font["head"].unitsPerEm
        raster = ImageFont.truetype(BytesIO(font_bytes), round(size * 8))
        for code in GLYPHS:
            rgba, metrics = distance_glyph(font, cmap, raster, code, scale, 8)
            w, h = rgba.shape[1], rgba.shape[0]
            x, y = reserve(occupied, w, h)
            pixels[y:y + h, x:x + w] = rgba
            chars.append(code)
            records.append((x, y, *metrics))
            previews.append(Image.fromarray(rgba))
            print(f"{font_id} U+{code:04X}: {x},{y} {w}x{h}")
        assert pixels[original_occupied].tobytes() == np.frombuffer(gpu[:width * height * 4], np.uint8).reshape(height, width, 4)[original_occupied].tobytes()
        header = bytearray(original[:88])
        struct.pack_into("<I", header, 0x44, len(chars))
        struct.pack_into("<Q", header, 0x50, 88 + 32 * len(chars))
        packed = header + struct.pack(f"<{len(chars)}I", *chars)
        packed += b"".join(struct.pack("<7f", *r) for r in records)
        (output / (font_id + ".font")).write_bytes(packed)
        # Preserve native mip data except rectangles affected by the new glyphs.
        # Rebuild only those rectangles at each level, retaining all other texels.
        mip_count = struct.unpack_from("<I", main_bytes, 0xC0 + 28)[0]
        edited = bytearray(gpu)
        edited[:width * height * 4] = pixels.tobytes()
        affected = np.any(pixels != np.frombuffer(gpu[:width * height * 4], np.uint8).reshape(height, width, 4), axis=2)
        previous = Image.fromarray(pixels)
        offset = width * height * 4
        mw, mh = width, height
        for _ in range(1, mip_count):
            nw, nh = max(1, mw // 2), max(1, mh // 2)
            next_image = previous.resize((nw, nh), Image.Resampling.BOX)
            next_mask = np.asarray(Image.fromarray(affected.astype(np.uint8) * 255).resize((nw, nh), Image.Resampling.BOX)) > 0
            mip = np.frombuffer(gpu[offset:offset + nw * nh * 4], np.uint8).reshape(nh, nw, 4).copy()
            mip[next_mask] = np.asarray(next_image)[next_mask]
            edited[offset:offset + nw * nh * 4] = mip.tobytes()
            previous = Image.fromarray(mip)
            affected = next_mask
            offset += nw * nh * 4
            mw, mh = nw, nh
        assert offset == len(gpu)
        (output / (texture_id + ".texture.gpu")).write_bytes(edited)
    preview = Image.new("RGBA", (len(previews) * 100, 120), (0, 0, 0, 255))
    for i, im in enumerate(previews):
        alpha = im.getchannel("A").point(lambda p: max(0, min(255, (p - 110) * 10)))
        shown = Image.new("RGBA", im.size, (255, 255, 255, 255))
        shown.putalpha(alpha)
        preview.alpha_composite(shown.resize((im.width * 2, im.height * 2)), (i * 100, 10))
    preview.save(output / "glyph-preview.png")


if __name__ == "__main__":
    main()
