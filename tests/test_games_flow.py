"""Real launcher/helper exec and lock; run stock ARM926 RetroArch with simulated devices."""
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile

root, headers = (Path(arg).resolve() for arg in sys.argv[1:3])
arm = sys.argv[3:] == ["--arm-launcher"]
tests = Path(__file__).resolve().parent
src = tests.parent / "src"
etc = tests.parent / "rootfs/etc"
with tempfile.TemporaryDirectory() as work:
    tmp = Path(work)
    data = tmp / "flip-data"
    home = data / "RetroArch"
    games = data / "ROMs"
    bin_dir = tmp / "bin"
    games.mkdir(parents=True)
    (tmp / "flip-app").mkdir()
    bin_dir.mkdir()
    home.mkdir()
    (tmp / "flip-data.mounted").touch()
    name = "Probe (1).gb"
    rom = games / name
    sp.run([sys.executable, tests / "gb_probe.py", rom], check=True)
    (tmp / "systems").write_text("gearboy\tGearboy\tgb|gbc\n")
    (data / ".flip-games-v1").write_text(f"gb\t{name}\n")
    (tmp / "gearboy_libretro.so").symlink_to(root / "usr/lib/libretro/gearboy_libretro.so")
    sp.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
            "-shared", "-fPIC", f"-I{headers}", tests / "game_keys.c", "-o", tmp / "keys.so"], check=True)

    qemu = sp.check_output(["which", "qemu-arm"], text=True).strip()

    def script(p, text):
        p.write_text(text)
        p.chmod(0o755)

    def build(name, files, flags):
        elf = bin_dir / (name + ".arm" if arm else name)
        compiler = ["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os"] if arm else ["gcc"]
        if arm and name == "flip-launcher":
            compiler += ["-static"]
        if arm and name == "flip-helper":
            compiler += [f"-I{headers}"]
            flags = [str(root / "usr/lib/flip-miyoo/libz.so.1") if x == "-lz" else x for x in flags]
        defines = ["-D_GNU_SOURCE", "-Wall", "-Wextra", "-Werror", f"-I{src}",
                   f'-DFLIP_RUN="{tmp}"', f'-DFLIP_LIBRETRO="{tmp}"', f'-DFLIP_BIN="{bin_dir}"']
        if not arm:
            sp.run([*compiler, *defines, *files, *flags, "-o", elf], check=True)
        else:
            # Zig's ELF driver does not implement GNU --wrap. Rename only
            # external calls in the production callers; leave the fixtures real.
            wrapped = [item.split("=", 1)[1] for flag in flags if flag.startswith("-Wl,")
                       for item in flag.split(",")[1:]]
            objects = []
            for source in files:
                obj = tmp / f"{name}-{source.stem}.o"
                aliases = []
                if source.stem in ("homebrew", "launcher", "games"):
                    aliases = [f"-D{fn}=__wrap_{fn}" for fn in wrapped if fn != "stat"]
                if source.stem == "games_helper_devices":
                    aliases = ["-D__real_open=open", "-DFLIP_ARM_TEST"]
                sp.run([*compiler, *defines, *aliases, *[f for f in flags if f.startswith("-D")], "-c", source, "-o", obj], check=True)
                objects.append(obj)
            libs = [f for f in flags if not f.startswith(("-Wl,", "-D"))]
            sp.run([*compiler, *objects, *libs, "-o", elf], check=True)
            script(bin_dir / name, f'''#!/bin/sh
exec "{qemu}" -cpu arm926 -L "{root}" -E LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo:{root}/usr/lib "{elf}" "$@"
''')

    build("flip-launcher", [*(src / f"{n}.c" for n in
                              ("launcher", "games", "apps", "screen", "theme", "battery")),
                            tests / "games_flow.c"],
          ["-Wl,--wrap=screen_open,--wrap=screen_close,--wrap=screen_files,--wrap=screen_launcher"])
    build("flip-helper", [src / "homebrew.c", src / "ipk.c", tests / "games_helper_devices.c"],
          [f'-DGAME_SCRIPT="{tmp}/runner"', "-lz",
           "-Wl," + ",".join("--wrap=" + f for f in (
               "getuid", "getgid", "setuid", "setgid", "setgroups", "tcgetattr", "tcsetattr",
               "ioctl", "mount", "umount2", "chmod", "chown", "open", "stat"))])

    runner = (etc / "flip-game").read_text().replace("/run/flip-data", str(data))
    runner = runner.replace("/usr/lib/libretro/", work+"/").replace("/usr/share/libretro/systems", work+"/systems")
    runner = runner.replace("/bin/busybox ", "").replace("/etc/retroarch.cfg", work+"/defaults")
    script(tmp / "runner", runner.replace("/bin/retroarch", work+"/frontend"))
    cfg = (etc / "retroarch.cfg").read_text().replace("/run/flip-data", str(data))
    (tmp / "defaults").write_text(cfg + 'audio_device = "null"\n')
    script(tmp / "frontend", f'''#!/bin/sh
set -eu
test -d "{tmp}/flip-usb.lock"
if [ "{int(arm)}" -eq 1 ]; then
    tr '\\000' '\\n' < "/proc/$PPID/cmdline" | grep -Fx "{bin_dir}/flip-helper.arm" >/dev/null
else
    test "$(readlink "/proc/$PPID/exe")" = "{bin_dir}/flip-helper"
fi
printf '%s\n' "$PPID" > "{tmp}/helper-pid"
if [ -e "{tmp}/crash" ]; then kill -SEGV $$; fi
exec 8</dev/zero
export SDL_VIDEODRIVER=dummy ALSA_CONFIG_PATH="{tests}/alsa-null.conf"
exec "{qemu}" -cpu arm926 -L "{root}" -E LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo:{root}/usr/lib \\
    -E LD_PRELOAD={tmp}/keys.so "{root}/bin/retroarch" -v "$@" >"{tmp}/log" 2>&1
''')

    def launch(expected):
        (tmp / "opens").unlink(missing_ok=True)
        (tmp / "helper-pid").unlink(missing_ok=True)
        # Resume without a needless scan: then actually launch the cached game.
        run = sp.Popen([bin_dir / "flip-launcher", "--resume-game", name, "0"],
                       cwd=tmp, env=dict(os.environ, FIRST_KEYS="A", RETURN_KEYS="BBL"),
                       text=True, stdout=sp.PIPE, stderr=sp.PIPE)
        stdout, stderr = run.communicate(timeout=40)
        assert run.returncode == 1 and stdout.endswith("tile 2\ntile 1\n"), (stdout, stderr)
        game_frames = [line for line in stdout.splitlines() if line.startswith("Game Boy: Probe (1)")]
        assert len(game_frames) >= 2 and expected in game_frames[1], (
            stdout, stderr, (tmp / "log").read_text() if (tmp / "log").exists() else "")
        assert not (tmp / "flip-usb.lock").exists()
        pids = (tmp / "opens").read_text().splitlines()
        assert pids == [str(run.pid), str(run.pid)], (pids, stdout, stderr)
        if (tmp / "helper-pid").exists():
            assert (tmp / "helper-pid").read_text().strip() == str(run.pid)
        if expected == "Game Boy: Probe (1) (-)" and not (tmp / "crash").exists():
            log = (tmp / "log").read_text()
            assert "Content ran for" in log and "Initialized PLAYBACK" in log, log

    launch("Game Boy: Probe (1) (-)")
    config = home / "retroarch.cfg"
    config.write_text(config.read_text().replace('savestate_auto_load = "false"', 'savestate_auto_load = "true"'))
    before = config.read_bytes()
    (data / ".flip-game-profiles-v1").write_text(f"{name}\tgearboy\t-\t2\n")
    launch("Game Boy: Probe (1) (-)")
    assert config.read_bytes() == before
    assert "Auto-loading save state" in (tmp / "log").read_text()
    assert "game.cfg" in (tmp / "log").read_text()
    assert (home / "saves" / name / "Probe (1).srm").read_bytes()[1] == 0x42
    assert (home / "states" / name / "Probe (1).state.auto").stat().st_size
    (tmp / "crash").touch()
    launch("GAME COULD NOT START OR STOPPED")
    (tmp / "crash").unlink()
    (tmp / "gearboy_libretro.so").unlink()
    launch("gearboy core missing")
    print("PASS: real exec/return PID, MTP lock, ARM926 RetroArch/SRAM/savestate/override, error and signal recovery")
