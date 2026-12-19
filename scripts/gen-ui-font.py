#!/usr/bin/env python3
"""Rasterize DejaVu Sans Bold for the launcher; no runtime font dependency."""
import argparse
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('font', type=Path)
a = p.parse_args()
bits = bytearray()
tables = []
for size, name in [(20, 'ui_large'), (12, 'ui_small')]:
    font = ImageFont.truetype(str(a.font), size)
    glyphs = []
    for code in list(range(32, 127)) + [193, 201, 205, 211, 218, 220, 209, 225, 233, 237, 243, 250, 252, 241]:
        width = round(font.getlength(chr(code)))
        assert 0 < width <= 24
        image = Image.new('1', (width, 22))
        ImageDraw.Draw(image).text((0, -2 if size == 20 else 1), chr(code), font=font, fill=1)
        rows = [sum(bool(image.getpixel((x, y))) << x for x in range(width)) for y in range(22)]
        while rows and not rows[-1]:
            rows.pop()
        top = next((y for y, row in enumerate(rows) if row), 0)
        glyphs.append(f'{{{code},{len(bits)},{width},{len(rows)},{top}}},')
        for row in rows:
            bits.extend(row.to_bytes((width + 7) // 8, 'little'))
    tables.append(f'static const struct ui_glyph {name}[] = {{\n' + '\n'.join(glyphs) + '\n};')
assert len(bits) < 65536
out = ['/* DejaVu Sans Bold, rasterized at authoring time. See licenses/DejaVu.txt. */',
       'struct ui_glyph { unsigned short code, offset; unsigned char width, height, top; };',
       'static const unsigned char ui_bits[] = {']
for offset in range(0, len(bits), 24):
    out.append(','.join(str(b) for b in bits[offset:offset+24]) + ',')
out.append('};')
out.extend(tables)
Path(__file__).resolve().parents[1].joinpath('src/ui-font.h').write_text('\n'.join(out) + '\n')
