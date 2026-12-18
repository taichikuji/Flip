#!/usr/bin/env python3
"""The optional Linux splash uses the same artwork as the bootloader splash."""
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from splash import HEIGHT, WIDTH, splash_bmp, splash_header

bmp = splash_bmp()
assert bmp[:2] == b"BM"
assert struct.unpack_from("<iiHHI", bmp, 18) == (320, 240, 1, 8, 0)
assert int.from_bytes(bmp[46:50], "little") == 256
offset = int.from_bytes(bmp[10:14], "little")
indexes = b"".join(bmp[offset + row * WIDTH:offset + (row + 1) * WIDTH]
                   for row in reversed(range(HEIGHT)))
assert set(indexes) == {0, 1}
assert indexes[0] == 0
assert indexes[96 * WIDTH + 203] == 1  # P stem
assert indexes[96 * WIDTH + 231] == 0  # P counter
colors = []
for i in range(2):
    b, g, r = bmp[54 + 4 * i:57 + 4 * i]
    colors.append(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))
runs = re.findall(r"\{ (\d+), (0x[0-9a-f]+) \}", splash_header())
frame = []
for count, value in runs:
    assert 0 < int(count) <= 65535
    frame.extend([int(value, 16)] * int(count))
assert len(frame) == WIDTH * HEIGHT
assert frame == [colors[index] for index in indexes]
print("PASS: bootloader palette bitmap and optional panel splash match pixel for pixel")
