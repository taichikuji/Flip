"""CC0 blank chips and tiny original CPU loops, never copied game data."""
from zipfile import ZipFile, ZIP_DEFLATED


def boards():
    # MAME identifies the board by set name. Z80: jump to offset zero.
    with ZipFile("pacman.zip", "w", ZIP_DEFLATED) as z:
        for pos in "6e 6f 6h 6j 5e 5f".split():
            z.writestr("pacman."+pos, b"\xc3".ljust(4096, b"\0"))
        z.writestr("82s123.7f", bytes(32))
        for pos in ("4a", "1m", "3m"):
            z.writestr("82s126."+pos, bytes(256))
    # 68000: stack, reset vector and BRA to self, interleaved even/odd.
    program = bytes.fromhex("00ff8000 00000008 60fe")
    with ZipFile("sf2.zip", "w", ZIP_DEFLATED) as z:
        for i, name in enumerate("30g 37g 31g 38g 28g 35g".split()):
            z.writestr("sf2e."+name, program[i::2].ljust(131072, b"\0"))
        for pos in "29a 36a 18 19 09 06 08 05 07 15 17 14 16 25 27 24 26".split():
            z.writestr("sf2_"+pos+".bin", bytes(65536 if pos == "09" else 131072 if pos in ("29a","36a","18","19") else 524288))
    # No CPS2 keys or Neo Geo firmware. Exercise the missing component paths.
    with ZipFile("ssf2.zip", "w", ZIP_DEFLATED) as z:
        for pos in "ssfe-03b ssfe.04 ssfe.05 ssfe-06b ssfe.07".split():
            z.writestr(pos, bytes(524288))
        for n in range(13, 21):
            z.writestr(f"ssf.{n}m", bytes(2097152 if n % 2 else 1048576))
        z.writestr("ssf-01a", bytes(131072))
        for n in range(1, 9):
            z.writestr(f"ssf.q0{n}", bytes(524288))
    with ZipFile("nam1975.zip", "w", ZIP_DEFLATED) as z:
        z.writestr("001-p1.bin", program.ljust(524288, b"\0"))
        for pos in "s1 m1 c1 c2 c3 c4 c5 c6".split():
            z.writestr("001-"+pos+".bin", bytes(524288 if pos.startswith("c") else 65536))
