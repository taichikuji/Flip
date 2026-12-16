"""CC0 synthetic media. Only create these inside an empty test directory."""
from pathlib import Path
import struct
import subprocess
import sys
from arcade import boards


def put(size, *segments):
    out = bytearray(size)
    for offset, raw in segments:
        data = bytes.fromhex(raw) if isinstance(raw, str) else raw
        assert offset + len(data) <= size
        out[offset:offset+len(data)] = data
    return out


def media():
    for suffix in ("gb", "gbc"):
        game = Path("probe." + suffix)
        subprocess.run([sys.executable, Path(__file__).resolve().parents[1] / "gb_probe.py", game], check=True)
        yield "gearboy", game.name, game.read_bytes()

    # 6502 reset at $8000. Cycle universal background colour in vblank.
    nes = put(16400, (0, b"NES\x1a\x01"), (16, "78 2c 02 20 10 fb a9 3f 8d 06 20 a9 00 8d 06 20 e8 8e 07 20 4c 01 80"),
              (16394, "0080 0080 0080"))
    yield "quicknes", "probe.nes", nes
    # LoROM reset vector and CGRAM colour loop.
    yield "snes9x2002", "probe.sfc", put(32768, (0, "78 a9 0f 8d 00 21 9c 21 21 e8 8e 22 21 8e 22 21 80 f4"),
        (0x7fc0, b"FLIP".ljust(21) + bytes.fromhex("20 00 05 00 01 00 00 ff ff 00 00")), (0x7ffc, "00 80"))
    # ARM mode 3 framebuffer fill loop, no vendor logo.
    yield "mgba", "probe.gba", put(65536, (0, "2e0000ea"), (0xb2, "96"),
        (0xc0, "0103a0e3 011ba0e3 031081e2 b010c0e1 0604a0e3 012082e2 b220c0e0 fcffffea"))
    for ext, flag in (("sms", 0x4c), ("gg", 0x6c)):
        yield "gearsystem", "probe."+ext, put(32768, (0, "f3 06 00 04 78 d3 bf 3e 87 d3 bf c3 03 00"),
            (0x7ff0, b"TMR SEGA"), (32767, bytes([flag])))
    yield "picodrive", "probe.md", put(65536, (0, "00ffff00 00000200"), (256, b"SEGA MEGA DRIVE "),
        (0x1f0, b"U"), (512, "46fc2700 33fc8144 00c00004 303c8700 33c0 00c00004 5240 0240003f 00408700 60f0"))
    yield "mednafen_pce_fast", "probe.pce", put(8192, (0, "78 d4 a9 ff 53 01 a9 00 53 02 e8 8e 04 04 80 fa"), (8190, "00 e0"))
    for ext, mode in (("ngp", 0), ("ngc", 16)):
        yield "race", "probe."+ext, put(65536, (0, b"COPYRIGHT BY SNK CORPORATION"), (28, "40002000"),
            (35, bytes([mode])), (36, b"FLIP PROBE  "), (64, "68 fe"))
    for ext, mode in (("ws", 0), ("wsc", 1)):
        yield "mednafen_wswan", "probe."+ext, put(131072, (131056, "ea 00 00 00 f0"), (65536, "40 e6 01 eb fb"),
            (131063, bytes([mode])))
    yield "stella2014", "probe.a26", put(4096, (0, "e8 86 09 85 02 4c 00 f0"), (4092, "00 f0 00 f0"))
    yield "prosystem", "probe.a78", put(16512, (0, b"\x01ATARI7800".ljust(17)),
        (49, "00004000"), (128, "78 e8 86 20 4c 01 c0"), (16508, "00 c0 00 c0"))
    yield "gearcoleco", "probe.col", put(8192, (0, "aa55"), (10, "2080"), (32, "18 fe"))
    yield "fmsx", "probe.rom", put(16384, (0, "4142 1040"), (16, "3c d3 99 0e 87 79 d3 99 18 f6"))
    yield "fuse", "probe.z80", put(49182, (6, "0080 00ff"), (30+16384, " 3c d3 fe 18 fb"))
    yield "retro8", "probe.p8", b"""pico-8 cartridge // http://www.pico-8.com
version 16
__lua__
i=0
function _update()
 i=(i+1)%16
end
function _draw()
 cls(i)
end
"""
    yield "pcsx_rearmed", "probe.exe", put(4096, (0, b"PS-X EXE"), (16, struct.pack("<4I", 0x80010000, 0, 0x80010000, 2048)),
        (2048, "0080083c 42420934 002009ad ffff0010 00000000"))
    Path("track.bin").write_bytes(put(2048*300, (0, b"SEGADISCSYSTEM  "), (0x100, b"SEGA MEGA DRIVE ")))
    yield "genesisplusgx", "probe.cue", b'FILE "track.bin" BINARY\n TRACK 01 MODE1/2048\n INDEX 01 00:00:00\n'
    boards()
    for name in ("pacman", "sf2", "ssf2", "nam1975"):
        yield "mame2003_plus", name+".zip", Path(name+".zip").read_bytes()
