"""CC0 small programs and explicitly incomplete format probes."""
from pathlib import Path
import os
import subprocess
from fixtures import put


def extra():
    # One exported update() function, no imports.
    wasm = bytes.fromhex("0061736d01000000 010401600000 03020100 070a01067570646174650000 0a040102000b")
    yield "wasm4 uw8", "test.wasm", wasm
    yield "arduous", "test.hex", b":02000000FFCF30\n:00000001FF\n"
    yield "jaxe", "test.ch8", bytes.fromhex("00e0 6000 6100 a20c d015 1200 f0909090f0")
    yield "lowresnx", "test.nx", b'DO\nPRINT "FLIP"\nWAIT 10\nCLS\nLOOP\n'
    yield "lutro", "main.lua", b'function lutro.load() i=0 end function lutro.update(dt) i=(i+1)%255 end function lutro.draw() lutro.graphics.clear(i,0,0) end\n'
    yield "chailove", "test.chai", b'def load() {} def update(dt) {} def draw() { love.graphics.print("FLIP", 8, 8); }\n'
    lua = b'function TIC() cls(time()//30%16) end\n'
    yield "tic80", "test.tic", bytes([5, len(lua), 0, 0])+lua
    yield "gme", "test.nsf", put(129, (0, "4e45534d1a 01 01 01 0080 0080 0080"), (110, "ff40"), (128, "60"))
    yield "potator", "test.sv", put(32768, (0, "78 e8 8e 00 40 4c 01 80"), (32764, "0080 0080"))
    yield "atari800 a5200", "test.a52", put(32768, (0, "4c 00 40"), (32766, "00 40"))
    yield "bk", "test.bin", bytes.fromhex("0002 0200 ff01")
    yield "freechaf", "test.chf", put(2048, (0, "55 2b 90 fe"))
    yield "freeintv", "test.int", bytes(16384)
    yield "o2em", "test.bin", bytes(2048)
    yield "handy", "test.lnx", put(65600, (0, b"LYNX"), (4, "0001 0000 0100"))
    yield "pokemini", "test.min", put(32768, (0x2100, b"MN"))
    yield "vecx", "test.vec", put(8192, (0, b"g GCE 1982\x80"), (10, "0000 00 20 fe"))
    yield "vemulator", "test.vms", bytes(65536)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i",
                    "sine=frequency=440:duration=4", "-ac", "2", "test.mp3"], check=True)
    yield "pocketcdg", "test.cdg", bytes([9, 1, 0, 0, 4])+bytes(24*600-5)
    yield "vaporspec", "test.vaporbin", bytes(4096)
    yield "81", "test.p", bytes(1024)
    yield "theodore", "test.m7", bytes(16384)
    yield "x1 quasi88", "test.d88", put(688, (28, "b0020000"))
    yield "minivmac", "test.dsk", bytes(409600)
    yield "gw", "test.mgw", bytes(1024)
    yield "jumpnbump", "test.dat", bytes(1024)
    yield "reminiscence", "level1.map", bytes(1024)
    yield "ecwolf", "test.wl6", bytes(1024)
    yield "tyrquake", "pak0.pak", b"PACK"+bytes(8)
    yield "nxengine", "Doukutsu.exe", bytes(1024)
    yield "cannonball", "test.game", b""
    yield "xrick", "test.zip", bytes.fromhex("504b0506")+bytes(18)
    if os.getenv("DINOTHAWR"):
        folder = Path(os.environ["DINOTHAWR"])
        Path("dino").symlink_to(folder, target_is_directory=True)
        yield "dinothawr", "dino/dinothawr.game", None
    if os.getenv("FREEDOOM"):
        yield "prboom", "doom1.wad", Path(os.environ["FREEDOOM"]).read_bytes()
