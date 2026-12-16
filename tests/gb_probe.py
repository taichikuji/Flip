"""CC0-1.0. Generate an original Game Boy diagnostic, without vendor logos."""
from pathlib import Path
import sys

rom = bytearray(32768)
rom[0x100:0x104] = bytes.fromhex("00 c3 50 01")
rom[0x134:0x139] = b"PROBE"
if Path(sys.argv[1]).suffix.lower() == ".gbc":
    rom[0x143] = 0x80  # Colour-capable cartridge
rom[0x147:0x14a] = bytes([3, 0, 2])  # MBC1, battery, 8 KiB SRAM
rom[0x14d] = (-sum(rom[0x134:0x14d])-25) & 255
# Enable SRAM and increment byte 0 once per cold launch.
# Latch 0x42 at SRAM byte 1 on button input. Play a pulse tone. Wait for VBlank and switch the background on A/B/Select/Start.
code = bytes.fromhex("""
f3 3e 0a ea 00 00 21 00 a0 34
3e 80 e0 26 3e 44 e0 24 3e 11 e0 25
af e0 10 3e 80 e0 11 3e 70 e0 12 3e d6 e0 13 3e 86 e0 14
3e 10 e0 00
f0 44 fe 90 38 fa
f0 00 e6 0f fe 0f 3e 00 28 07 3e 42 ea 01 a0 3e ff e0 47
f0 44 fe 90 30 fa 18 df
""")
rom[0x150:0x150+len(code)] = code
rom[0x14e:0x150] = (sum(rom) & 65535).to_bytes(2, "big")
with Path(sys.argv[1]).open("xb") as f:
    f.write(rom)
