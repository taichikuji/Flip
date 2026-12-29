"""Prepare the pinned plain-cartridge core without the original firmware."""
from pathlib import Path
import re
import sys

root = Path(sys.argv[1])


def replace(path, pattern, replacement):
    path = root / path
    data, count = re.subn(pattern, replacement, path.read_bytes(), flags=re.S)
    if count != 1:
        raise ValueError(f'unexpected source: {path}')
    path.write_bytes(data)


replace('src/globals.c', rb'uint8 APUROM \[64\] =\s*\{.*?\};',
        b'uint8 APUROM [64] =\n{\n' + (root / 'romdev_iplrom.h').read_bytes() + b'};')
replace('src/dsp1emu.c', rb'const unsigned short DSP1ROM\[1024\] =\s*\{.*?\};',
        b'/* DSP-1 cartridges are not supported by this plain-cart build. */\r\n'
        b'const unsigned short DSP1ROM[1024] = {0};')
replace('libretro/libretro.c', rb'   if \(!\(loaded = LoadROM\(\)\)\)\n      return false;',
        b'   if (!(loaded = LoadROM()))\n      return false;\n\n'
        b'   /* No DSP firmware: accept only ordinary cartridges. */\n'
        b'   if (Memory.ROMType > 2 || Settings.DSP1Master || Settings.SuperFX ||\n'
        b'       Settings.SA1 || Settings.C4 || Settings.SDD1 || Settings.SRTC)\n'
        b'      return false;')
