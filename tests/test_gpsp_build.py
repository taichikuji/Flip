"""Verify that both rebuilt gpSP cores read past the capped buffer on ARM926."""
from pathlib import Path
import re
import struct
import subprocess as sp
import sys
import tempfile

root, binaries, headers = (Path(arg).resolve() for arg in sys.argv[1:4])
probe = Path(__file__).with_name("cores").resolve()


def cartridge(path, size, colour):
    with path.open("wb") as cart:
        cart.truncate(size)
        cart.write(bytes.fromhex("2e0000ea"))  # ARM branch to 0xc0
        cart.seek(0xB2)
        cart.write(b"\x96")
        cart.seek(0xC0)
        # Mode 3. Read RGB555 from the final ROM page and fill the framebuffer.
        code = (0xE3A00301, 0xE3A01B01, 0xE3811003, 0xE1C010B0,
                0xE59F3018, 0xE1D320B0, 0xE3A00406, 0xE3A01C96,
                0xE0C020B2, 0xE2511001, 0x1AFFFFFC, 0xEAFFFFFE, 0x08000000 + size - 4)
        cart.write(struct.pack("<13I", *code))
        cart.seek(size - 4)
        cart.write(struct.pack("<I", colour))


with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    selected = work / "libcandidate.so"
    selected.symlink_to(binaries / "gpsp-32MiB_libretro.so")
    runner = work / "driver.c"
    runner.write_text(r'''
#define main probe_main
#include "probe.c"
#undef main
int main(int argc, char **argv)
{
    int result = probe_main(argc, argv);
    printf("VIDEO %08x\n", previous);
    return result;
}
'''.lstrip())
    executable = work / "probe"
    sp.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s",
            "-Os", "-dynamic", "-I", headers, "-I", probe, runner, "-L",
            work, "-lcandidate", root / "lib/libgcc_s.so.1", "-o", executable], check=True)

    for size in (16, 32):
        fingerprints = []
        for colour in (0x001F, 0x03E0):
            game = work / "tail.gba"
            cartridge(game, size * 1024**2, colour)
            outputs = []
            for limit in (32, 4):
                selected.unlink()
                selected.symlink_to(binaries / f"gpsp-{limit}MiB_libretro.so")
                out = sp.check_output([
                    "qemu-arm", "-cpu", "arm926", "-L", root,
                    "-E", f"LD_PRELOAD={root}/lib/libgcc_s.so.1",
                    "-E", f"LD_LIBRARY_PATH={work}:{root}/usr/lib/flip-miyoo",
                    executable, game,
                ], cwd=work, text=True, timeout=30)
                assert re.search(r"^RESULT frames=120 changes=\d+ audio=[1-9]\d+ stop=0$", out, re.M), out
                assert re.search(r"^VIDEO [0-9a-f]{8}$", out, re.M), out
                outputs.append(out)
            assert outputs[0] == outputs[1], outputs
            fingerprints.append(re.search(r"^VIDEO (.+)$", outputs[0], re.M)[1])
        assert fingerprints[0] != fingerprints[1], "the frame did not depend on the ROM tail"
        print(f"PASS: {size} MiB, same frames/audio for both buffers, ROM tail affects pixels")
