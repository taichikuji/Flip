"""One ARM process and working directory per library and fixture."""
from pathlib import Path
import os
import shutil
import subprocess as sp
import sys
import tempfile
from fixtures import media

root, headers = (Path(arg).resolve() for arg in sys.argv[1:3])
cores = Path(os.environ.get("TEST_CORES", root / "usr/lib/libretro")).resolve()
src = Path(__file__).with_name("probe.c").resolve()


def frontend(core, arg):
    with tempfile.TemporaryDirectory(dir=work) as folder:
        home = Path(folder)
        (home/"BIOS").mkdir()
        cfg = home/"test.cfg"
        settings = (root/"etc/retroarch.cfg").read_text().replace("/run/flip-data", folder)
        settings = settings.replace("/usr/share/libretro", str(Path(work)/"metadata"))
        settings = settings.replace('"/usr/lib/libretro"', f'"{cores}"')
        cfg.write_text(settings + 'audio_device = "null"\n')
        log = home/"log"
        with log.open("wb") as stream:
            try:
                result = sp.run(["qemu-arm", "-cpu", "arm926", "-L", root,
                    "-E", f"LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo",
                    os.getenv("FRONTEND", root/"bin/retroarch"), "-v", "--config", cfg,
                    "--max-frames", "120", "-L", cores/(core+"_libretro.so"),
                    *([] if arg == "--builtin" else [arg])], cwd=folder, stdout=stream, stderr=sp.STDOUT,
                    env=dict(os.environ, HOME=folder, SDL_VIDEODRIVER="dummy",
                        ALSA_CONFIG_PATH=str(src.parents[1]/"alsa-null.conf")), timeout=25)
                code = result.returncode
            except sp.TimeoutExpired:
                code = "timeout"
        lines = log.read_text(errors="replace").splitlines()
        flags = [label for label, token in (("pcm", "Initialized PLAYBACK"), ("sram", "Saved successfully"),
                 ("exit", "Content ran for")) if any(token in line for line in lines)]
        print(core, Path(arg).name, code, *flags, flush=True)
        if os.getenv("LOG_DIR"):
            (Path(os.environ["LOG_DIR"])/(core+"-"+Path(arg).name)).write_bytes(log.read_bytes())


def run(core, arg):
    if os.getenv("TEST_FRONTEND"):
        return frontend(core, arg)
    with tempfile.TemporaryDirectory(dir=work) as folder:
        try:
            result = sp.run(["qemu-arm", "-cpu", "arm926", "-L", root,
                "-E", f"LD_PRELOAD={root}/lib/libgcc_s.so.1",
                "-E", f"LD_LIBRARY_PATH={work}:{root}/usr/lib/flip-miyoo",
                Path(work)/"probe", arg], cwd=folder, capture_output=True, timeout=30)
        except sp.TimeoutExpired:
            print(core, Path(arg).name, "timeout", flush=True)
            return
        lines = result.stdout.decode(errors="replace").splitlines()
        output = " ".join(line for line in lines if line.startswith(("CORE ", "READY", "REJECT", "RESULT")))
        print(core, Path(arg).name, result.returncode, output,
              result.stderr.decode(errors="replace")[:130].replace("\n", " ") if result.returncode else "", flush=True)


with tempfile.TemporaryDirectory() as work:
    os.chdir(work)
    if os.getenv("TEST_FRONTEND"):
        # The device mounts SYSTEM read-only. Confine the info cache to scratch.
        shutil.copytree(root/"usr/share/libretro", "metadata", ignore=shutil.ignore_patterns("*.cache"))
    lib = Path("libcandidate.so")
    lib.symlink_to(root/"usr/lib/libretro/gearboy_libretro.so")
    sp.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
            "-dynamic", "-I", headers, src, "-L", work, "-lcandidate", "-o", "probe"], check=True)
    for path in sorted(cores.glob("*_libretro.so")):
        core = path.name.removesuffix("_libretro.so")
        lib.unlink()
        lib.symlink_to(path)
        if not os.getenv("TEST_FRONTEND") and (not sys.argv[3:] or core in sys.argv[3:]):
            run(core, "--identify")
    from extra import extra
    fixtures = {name: data for _, name, data in media()}
    shared = {
        "probe.gb": "gearboy gambatte mgba", "probe.gbc": "gearboy gambatte mgba",
        "probe.gba": "gpsp mgba", "probe.nes": "quicknes fceumm",
        "probe.sfc": "snes9x2002 snes9x2005", "probe.md": "picodrive genesisplusgx genesisplusgxwide",
        "probe.sms": "smsplus gearsystem genesisplusgx picodrive", "probe.gg": "smsplus gearsystem genesisplusgx picodrive",
        "probe.pce": "mednafen_pce_fast", "probe.ngp": "race", "probe.ngc": "race",
        "probe.ws": "mednafen_wswan", "probe.wsc": "mednafen_wswan", "probe.a26": "stella2014",
        "probe.a78": "prosystem", "probe.rom": "fmsx bluemsx", "probe.col": "gearcoleco",
        "probe.z80": "fuse", "probe.p8": "retro8", "probe.exe": "pcsx_rearmed",
        "pacman.zip": "mame2000 mame2003 mame2003_plus", "sf2.zip": "mame2003_plus",
        "ssf2.zip": "mame2003_plus", "nam1975.zip": "mame2003_plus", "probe.cue": "genesisplusgx",
    }
    for ids, name, data in [*((ids, name, fixtures[name]) for name, ids in shared.items()), *extra(),
                             ("2048 gong mrboom dinothawr cap32 numero scummvm", "--builtin", None)]:
        for core in ids.split():
            if sys.argv[3:] and core not in sys.argv[3:]:
                continue
            lib.unlink()
            lib.symlink_to(cores/(core+"_libretro.so"))
            if data is not None:
                Path(name).write_bytes(data)
            run(core, Path(name).resolve() if name != "--builtin" else name)
