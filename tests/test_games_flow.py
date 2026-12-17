"""Native Launcher/Explorer, actual shell gate and runner, ARM RetroArch via QEMU."""
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile

root, headers = (Path(arg).resolve() for arg in sys.argv[1:])
tests = Path(__file__).resolve().parent
src = tests.parent / "src"
catalog = root / "usr/share/libretro/systems"
ids = []
if catalog.exists():
    ids = [row.split()[0] for row in catalog.read_text().splitlines()]

with tempfile.TemporaryDirectory() as work:
    tmp = Path(work)
    data = tmp / "flip-data"
    home = data / "RetroArch"
    games = data / "ROMs"
    games.mkdir(parents=True)
    home.mkdir()
    (tmp / "flip-data.mounted").touch()
    rom = games / "Mono (1).gbc"
    sp.run([sys.executable, tests / "gb_probe.py", tmp / "mono.gb"], check=True)
    rom.write_bytes((tmp / "mono.gb").read_bytes())
    sp.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
            "-shared", "-fPIC", f"-I{headers}", tests / "game_keys.c", "-o", tmp / "keys.so"], check=True)

    def build(name, dependencies):
        source = (src / (name+".c")).read_text().replace("/etc/flip-explorer", work+"/gate")
        source = source.replace("/run/flip-data", str(data))
        source = source.replace("/usr/share/libretro/systems", str(catalog))
        # Already running as an ordinary host user.
        source = source.replace("setgroups(0, NULL) || setgid(1001) || setuid(1004)", "0")
        local = tmp / (name+".c")
        local.write_text(source)
        sp.run(["gcc", "-D_GNU_SOURCE", f"-I{src}", local, tests / "games_flow.c",
                *(src / (dep+".c") for dep in dependencies),
                "-Wl,--wrap=screen_open,--wrap=screen_close,--wrap=screen_files,"
                "--wrap=screen_launcher,--wrap=screen_apps", "-o", tmp / name], check=True)

    build("launcher", ["apps", "screen", "theme", "battery"])
    build("explorer", ["editor", "screen", "theme", "battery"])

    def script(name, text):
        path = tmp / name
        path.write_text(text)
        path.chmod(0o755)

    gate = (root / "etc/flip-explorer").read_text().replace("/run/", work+"/")
    gate = gate.replace("/bin/flip-explorer", "FIRST_KEYS=$PICK "+work+"/explorer")
    gate = gate.replace("/bin/flip-homebrew --game", work+"/runner")
    script("gate", gate)
    core = tmp / "gearboy_libretro.so"
    runner = (root / "etc/flip-game").read_text().replace("/run/flip-data", str(data))
    runner = runner.replace("/usr/lib/libretro/", work+"/").replace("/usr/share/libretro/systems", str(catalog))
    runner = runner.replace("/bin/busybox ", "").replace("/etc/retroarch.cfg", work+"/defaults")
    script("runner", runner.replace("/bin/retroarch", work+"/frontend"))
    cfg = (root / "etc/retroarch.cfg").read_text().replace("/run/flip-data", str(data))
    (tmp / "defaults").write_text(cfg + 'audio_device = "null"\n')
    script("frontend", f'''#!/bin/sh
exec qemu-arm -cpu arm926 -L "{root}" -E LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo \\
    -E LD_PRELOAD={tmp}/keys.so "{root}/bin/retroarch" -v "$@" >"{tmp}/log" 2>&1
''')

    def launch(error=None, pick="A", system="gearboy"):
        prefix = "D" * ids.index(system) + "A" if ids else ""
        env = dict(os.environ, HOME=str(home), PICK=prefix+pick, FIRST_KEYS="LA", RETURN_KEYS="BL" if error else "L",
                   SDL_VIDEODRIVER="dummy", ALSA_CONFIG_PATH=str(tests / "alsa-null.conf"))
        run = sp.run([tmp / "launcher"], cwd=tmp, env=env, text=True, capture_output=True, timeout=40)
        # EOF on the last synthetic evdev queue terminates the real main loop.
        assert run.returncode == 1 and run.stdout.endswith("tile 2\ntile 1\n"), run
        assert not (tmp / "flip-usb.lock").exists()
        if error:
            assert error in run.stdout, run
        else:
            assert "error " not in run.stdout, run
            log = (tmp / "log").read_text()
            assert "Content ran for" in log and "Initialized PLAYBACK" in log, log
            if system == "gearboy":
                assert "Saved successfully" in log

    content = rom.read_bytes()
    rom.write_bytes(b"")
    launch("Game missing or empty")
    rom.write_bytes(content)
    launch("core missing")
    core.symlink_to(root / "usr/lib/libretro/gearboy_libretro.so")
    options = home / ".retroarch/config/Gearboy/Gearboy.opt"
    options.parent.mkdir(parents=True)
    options.write_text('gearboy_bootrom_dmg = "Enabled"\n')
    launch("dmg_boot.bin")
    options.write_text('gearboy_bootrom_gbc = "Enabled"\n')
    launch()
    config = home / "retroarch.cfg"
    config.write_text(config.read_text().replace('savestate_auto_load = "false"', 'savestate_auto_load = "true"'))
    launch()
    assert "Auto-loading save state" in (tmp / "log").read_text()
    assert (home / "saves" / rom.name / "Mono (1).srm").read_bytes()[0] == 0
    original = home / "saves" / rom.name / "Mono (1).srm"
    assert original.read_bytes()[1] == 0x42
    # Same basename in a different folder must start with independent SRAM.
    (games / "Second").mkdir()
    rom.rename(games / "Second" / rom.name)
    config.write_text(config.read_text().replace('savestate_auto_load = "true"', 'savestate_auto_load = "false"'))
    launch(pick="AA")
    launch(pick="AA")
    second = home / "saves/Second" / rom.name / original.name
    assert second.read_bytes()[0] == 1 and original.read_bytes()[0] == 0
    for folder in ("", "Second"):
        assert (home / "states" / folder / rom.name / "Mono (1).state.auto").stat().st_size
    if ids:
        # Switch systems, reject a GB file for NES, and start without a file.
        sys.path.insert(0, str(tests / "cores"))
        from fixtures import media
        for key in ("fceumm", "gong"):
            file = key + "_libretro.so"
            (tmp / file).symlink_to(root / "usr/lib/libretro" / file)
        (games / "Second").rename(tmp / "backup")
        old = Path.cwd()
        try:
            os.chdir(tmp)
            nes = next(data for _, name, data in media() if name == "probe.nes")
        finally:
            os.chdir(old)
        (games / "other.gb").write_bytes(content)
        (games / "test.NES").write_bytes(nes)
        launch(system="fceumm")
        assert (home / "states/.cores/fceumm/test.NES/test.state.auto").stat().st_size
        launch(system="gong", pick="")
        print("PASS: system selection, NES filter, separate state, no-content Gong")
    print("PASS: launcher, picker, core/BIOS recovery, ARM saves, state reload, R1, Home navigation")
