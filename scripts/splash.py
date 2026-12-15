"""Render Flip's 320×240, 8-bit BMP for the V90 U-Boot splash."""

import struct
from pathlib import Path

WIDTH, HEIGHT = 320, 240
PAPER, INK, LIME = (244, 241, 223), (23, 39, 31), (169, 197, 60)

# Original lettering, drawn on an upright grid before the forward slant.
LETTERS = (
    (0, ((0, 0), (37, 0), (37, 8), (11, 8), (11, 16), (31, 16),
         (31, 24), (11, 24), (11, 40), (0, 40))),
    (47, ((0, 0), (11, 0), (11, 32), (35, 32), (35, 40), (0, 40))),
    (92, ((0, 0), (11, 0), (11, 40), (0, 40))),
    (113, ((0, 0), (33, 0), (41, 7), (41, 20), (33, 27),
           (11, 27), (11, 40), (0, 40))),
)


def splash_bmp():
    bitmap = bytearray(WIDTH * HEIGHT)

    def shape(offset, points, color):
        vertices = [(71 + offset + x + (40 - y) / 5, 100 + y)
                    for x, y in points]
        edges = tuple(zip(vertices, (*vertices[1:], vertices[0])))
        for y in range(100, 140):
            scan = y + 0.5
            intersections = sorted(
                x1 + (scan - y1) * (x2 - x1) / (y2 - y1)
                for (x1, y1), (x2, y2) in edges
                if min(y1, y2) <= scan < max(y1, y2)
            )
            for left, right in zip(intersections[::2], intersections[1::2]):
                for x in range(int(left), int(right)):
                    if left <= x + 0.5 < right:
                        bitmap[y * WIDTH + x] = color

    for offset, points in LETTERS:
        shape(offset, points, 1)
    shape(113, ((11, 8), (28, 8), (30, 10), (30, 17), (28, 19), (11, 19)), 0)
    shape(165, ((0, 32), (13, 32), (13, 40), (0, 40)), 2)

    # Match the stock splash format: uncompressed, 256-entry palette, bottom-up.
    palette = b"".join(bytes((b, g, r, 0)) for r, g, b in (PAPER, INK, LIME))
    palette += bytes(4 * (256 - 3))
    offset = 14 + 40 + len(palette)
    header = struct.pack("<2sIII", b"BM", offset + len(bitmap), 0, offset)
    dib = struct.pack("<IiiHHIIiiII", 40, WIDTH, HEIGHT, 1, 8, 0, len(bitmap),
                      0, 0, 256, 256)
    bottom_up = b"".join(bitmap[y * WIDTH:(y + 1) * WIDTH]
                         for y in range(HEIGHT - 1, -1, -1))
    return header + dib + palette + bottom_up


if __name__ == "__main__":
    import sys

    Path(sys.argv[1]).write_bytes(splash_bmp())
