"""Run extracted Beta 2 cores in disposable directories, outside the image."""
from pathlib import Path
import os
import subprocess as sp
import sys
import tempfile
from fixtures import media

root, cores, headers = (Path(arg).resolve() for arg in sys.argv[1:4])
src = Path(__file__).with_name("probe.c").resolve()
with tempfile.TemporaryDirectory() as work:
    os.chdir(work)
    lib = Path("libcandidate.so")
    lib.symlink_to(cores / "gearboy_libretro.so")
    sp.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
            "-dynamic", "-I", headers, src, "-L", work, "-lcandidate", "-o", "probe"], check=True)
    for core, name, data in media():
        if sys.argv[4:] and name not in sys.argv[4:]:
            continue
        lib.unlink()
        lib.symlink_to(cores / (core + "_libretro.so"))
        game = Path(name).resolve()
        game.write_bytes(data)
        folder = Path(name+".work")
        folder.mkdir()
        print(name, core, end=" ", flush=True)
        try:
            r = sp.run(["qemu-arm", "-cpu", "arm926", "-L", root, "-E",
                        f"LD_PRELOAD={root}/lib/libgcc_s.so.1", "-E", f"LD_LIBRARY_PATH={work}:{root}/usr/lib/flip-miyoo", Path("probe").resolve(), game],
                       cwd=folder, capture_output=True, timeout=35)
            lines = r.stdout.decode(errors="replace").splitlines()
            warnings = r.stderr.decode(errors="replace").splitlines()
            notices = [s for s in warnings if "NOT FOUND" in s or "BIOS" in s]
            if any("WRONG CHECKSUMS" in s for s in warnings):
                notices.append("synthetic CRC mismatch")
            print(*[s for s in lines if s.startswith(("CORE ", "RESULT ", "REJECT"))],
                  r.returncode, " ".join(notices) or " ".join(warnings[-2:]), flush=True)
        except sp.TimeoutExpired:
            print("timeout", flush=True)
