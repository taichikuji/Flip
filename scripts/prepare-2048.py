#!/usr/bin/env python3
"""Replace the upstream Apple IIgs font with Flip's licensed TIC-80 glyphs."""
from pathlib import Path
import shutil
import sys

kit = Path(__file__).resolve().parents[1]
root = Path(sys.argv[1])
source = root / 'game_noncairo.c'
text = source.read_text()
old_include = '#include "noncairo/font2.c"'
old_lookup = 'b = font_array[(string[col]^0x80)*8 + ypixel];'
if text.count(old_include) != 1 or text.count(old_lookup) != 1:
    raise SystemExit('Unexpected 2048 renderer; refusing to build the unpatched core')
text = text.replace(old_include, '#include "noncairo/flip-font.h"')
text = text.replace(old_lookup,
    'b = ypixel > 0 && ypixel < 7 && string[col] >= 32 && string[col] <= 126\n'
    '            ? (file_font[string[col] - 32][ypixel - 1] >> 1) : 0;')
source.write_text(text)
(root / 'noncairo/font2.c').unlink()
shutil.copyfile(kit / 'src/file-font.h', root / 'noncairo/flip-font.h')
shutil.copyfile(kit / 'licenses/TIC-80.txt', root / 'TIC-80.txt')

# Zig's ARM926 target is set by build-2048.sh, not the GCC-style CPU
# spelling in the historical Miyoo Makefile. Keep the remaining flags.
makefile = root / 'Makefile.libretro'
flags = makefile.read_text()
old_flags = '-march=armv5te -mtune=arm926ej-s'
if flags.count(old_flags) != 1:
    raise SystemExit('Unexpected 2048 ARM compiler flags')
makefile.write_text(flags.replace(old_flags, ''))
