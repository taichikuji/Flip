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
    (tmp / "systems").write_text("gearboy\tGearboy\tgb|gbc\ngambatte\tGambatte\tgb|gbc\n")
    (tmp / "consoles").write_text("gb\tGame Boy\tgambatte|gearboy\tgb\tauto\tsoft\n")
    (data / "Config").mkdir()
    factory_apps = tmp / "factory-apps"
    user_apps = data / "Config/Apps"
    factory_apps.mkdir()
    user_apps.mkdir()
    (factory_apps / "terminal.conf").write_text("mode=supervised\ntarget=/bin/echo\n")
    (factory_apps / "explorer.conf").write_text("mode=system\ntarget=/etc/flip-explorer\n")
    (user_apps / "terminal.conf").write_text("arg=literal $(false)\n")
    profiles = data / "Config/Games.ini"
    clock = tmp / "cpu-clock"
    clock.write_text("0\n")
    (data / ".flip-games-v1").write_text(f"gb\t{name}\n")
    for core in ("gearboy", "gambatte"):
        (tmp / f"{core}_libretro.so").symlink_to(root / f"usr/lib/libretro/{core}_libretro.so")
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
                   f'-DFLIP_RUN="{tmp}"', f'-DFLIP_CPU_CLOCK_RATE="{clock}"', f'-DFLIP_LIBRETRO="{tmp}"', f'-DFLIP_BIN="{bin_dir}"',
                   f'-DFLIP_FACTORY_APPS="{factory_apps}"', f'-DFLIP_USER_APPS="{user_apps}"']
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
                    aliases = ["-D__real_open=open", "-D__real_write=write", "-DFLIP_ARM_TEST"]
                sp.run([*compiler, *defines, *aliases, *[f for f in flags if f.startswith("-D")], "-c", source, "-o", obj], check=True)
                objects.append(obj)
            libs = [f for f in flags if not f.startswith(("-Wl,", "-D"))]
            sp.run([*compiler, *objects, *libs, "-o", elf], check=True)
            script(bin_dir / name, f'''#!/bin/sh
exec "{qemu}" -cpu arm926 -L "{root}" -E LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo:{root}/usr/lib "{elf}" "$@"
''')

    build("flip-launcher", [*(src / f"{n}.c" for n in
                              ("launcher", "games", "apps", "app-profile", "screen", "theme", "battery")),
                            tests / "games_flow.c"],
          ["-Wl,--wrap=screen_open,--wrap=screen_close,--wrap=screen_files"])
    build("flip-helper", [src / "homebrew.c", src / "ipk.c", src / "app-profile.c", tests / "games_helper_devices.c"],
          [f'-DGAME_SCRIPT="{tmp}/runner"', "-lz",
           "-Wl," + ",".join("--wrap=" + f for f in (
               "getuid", "getgid", "setuid", "setgid", "setgroups", "setrlimit", "tcgetattr", "tcsetattr",
               "ioctl", "mount", "umount2", "chmod", "chown", "open", "stat", "write"))])

    helper = bin_dir / "flip-helper"
    clock.write_text("720\n")
    console = sp.run([helper, "--app=terminal"], text=True, capture_output=True, timeout=15)
    assert console.returncode == 0 and console.stdout == "literal $(false)\n", console
    assert clock.read_text() == "0\n", "Terminal inherited a game clock"
    clock.write_text("720\n")
    blocked = sp.run([helper, "--app=terminal"], text=True, capture_output=True, timeout=15,
                     env={**os.environ, "CLOCK_FAULT": "stale-lease"})
    assert blocked.returncode == 1 and not blocked.stdout and "RESTART" in blocked.stderr, blocked
    assert clock.read_text() == "720\n"
    lock = tmp / "flip-usb.lock"
    lock.mkdir()
    blocked = sp.run([helper, "--app=terminal"], text=True, capture_output=True, timeout=15)
    assert blocked.returncode == 1 and not blocked.stdout and clock.read_text() == "720\n", blocked
    lock.rmdir()
    # Exercise the IPK helper's real descriptor entry point too. A malformed
    # package must never get as far as the importer with a stale lease.
    archive = tmp / "invalid.ipk"
    archive.write_bytes(b"not an IPK")
    invoke_ipk = ["sh", "-c", 'exec 3<"$1"; shift; exec "$@"', "sh", archive, helper]
    blocked = sp.run(invoke_ipk, text=True, capture_output=True, timeout=15,
                     env={**os.environ, "CLOCK_FAULT": "stale-lease"})
    assert blocked.returncode == 1 and "RESTART" in blocked.stderr and clock.read_text() == "720\n", blocked
    invalid = sp.run(invoke_ipk, text=True, capture_output=True, timeout=15)
    assert invalid.returncode != 0 and clock.read_text() == "0\n", invalid
    forbidden = sp.run([helper, "--app=explorer"], timeout=15)
    assert forbidden.returncode == 1
    print("PASS: helper uses the SYSTEM target and passes user arguments literally without gaining privileges")

    runner = (etc / "flip-game").read_text().replace("/run/flip-data", str(data))
    runner = runner.replace("/usr/lib/libretro/", work+"/").replace("/usr/share/libretro", work)
    runner = runner.replace("/bin/busybox ", "").replace("/etc/retroarch.cfg", work+"/defaults")
    runner = runner.replace("/etc/flip-retroarch", str(etc / "flip-retroarch"))
    # Pass ARM preloads to the guest loader, not to the host shell.
    runner = runner.replace("export LD_PRELOAD=", "export GAME_PRELOAD=")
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
head -n 1 "{clock}" > "{tmp}/clock-in-game"
exec 8</dev/zero
if [ -e "{tmp}/limit" ]; then
    # Linux SIGXFSZ. Let the real frontend see a short write on its 100 KiB dump.
    trap '' XFSZ
    ulimit -f 64
fi
if [ -e "{tmp}/crash" ]; then : > "$2"; kill -SEGV $$; fi
export SDL_VIDEODRIVER=dummy ALSA_CONFIG_PATH="{tests}/alsa-null.conf"
exec "{qemu}" -cpu arm926 -L "{root}" -E LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo:{root}/usr/lib \\
    -E LD_PRELOAD={tmp}/keys.so${{GAME_PRELOAD:+:{root}$GAME_PRELOAD}} "{root}/bin/retroarch" -v "$@" >"{tmp}/log" 2>&1
''')

    def launch(expected, *, fault="", clock_after="0", boot=False, recovery=False):
        # The mount wrapper does not actually give each run a fresh tmpfs.
        for marker in ("save-config", "config-written", "game-error", "game-ready"):
            (tmp / "flip-app" / marker).unlink(missing_ok=True)
        (tmp / "opens").unlink(missing_ok=True)
        (tmp / "helper-pid").unlink(missing_ok=True)
        # Resume without a needless scan: then actually launch the cached game.
        args = ["--boot"] if boot else ["--resume-game", name, "0"]
        run = sp.Popen([bin_dir / "flip-launcher", *args],
                       cwd=tmp, env=dict(os.environ, FIRST_KEYS="A", RETURN_KEYS="BBL", CLOCK_FAULT=fault),
                       text=True, stdout=sp.PIPE, stderr=sp.PIPE)
        stdout, stderr = run.communicate(timeout=40)
        if recovery:
            assert run.returncode == 1 and stdout.startswith("home:"), (stdout, stderr)
            assert expected in (tmp / "flip-boot.log").read_text().splitlines()[-1]
            assert not lock.exists() and clock.read_text().strip() == "0"
            return
        assert run.returncode == 1 and stdout.endswith("home: Game Boy\nhome: Recently Played\n"), (stdout, stderr)
        game_frames = [line for line in stdout.splitlines() if line.startswith("Game Boy: Probe (1)")]
        if boot:
            assert stdout.startswith("Game Boy: Probe (1)") and len(game_frames) == 1, stdout
        assert expected in game_frames[0 if boot else 1], (
            stdout, stderr, (tmp / "log").read_text() if (tmp / "log").exists() else "")
        assert not (tmp / "flip-usb.lock").exists()
        assert clock.read_text().splitlines()[0] == clock_after
        pids = (tmp / "opens").read_text().splitlines()
        assert pids == [str(run.pid), str(run.pid)], (pids, stdout, stderr)
        if (tmp / "helper-pid").exists():
            assert (tmp / "helper-pid").read_text().strip() == str(run.pid)
        if expected == "Game Boy: Probe (1) (-)" and not (tmp / "crash").exists():
            log = (tmp / "log").read_text()
            assert "Content ran for" in log and "Initialized PLAYBACK" in log, log
            assert "FLIP TEST: survived double R1" in log, log

    clock.write_text("720\n")
    launch("Game Boy: Probe (1) (-)")
    assert (tmp / "clock-in-game").read_text().strip() == "0"
    assert "gambatte_libretro.so" in (tmp / "log").read_text()
    assert (home / "states/.cores/gambatte" / name / "Probe (1).state.auto").stat().st_size
    config = home / "retroarch.cfg"
    profiles.write_text(f"[{name}]\ncore=gearboy\naspect=default\n[core:gearboy]\ncpu_mhz=720\n")
    previous = {p: p.read_bytes() for d in ("saves", "states") for p in (home / d).rglob("*") if p.is_file()}
    initial = config.read_bytes() + b'zz_custom = "keep"\n'
    config.write_bytes(initial)
    (tmp / "limit").touch()
    launch("RETROARCH CONFIG NOT SAVED")
    (tmp / "limit").unlink()
    assert "Content ran for" in (tmp / "log").read_text()
    assert (home / ".flip-session.cfg").stat().st_size in (32768, 65536)
    assert not (tmp / "flip-app/config-written").exists()
    assert config.read_bytes() == initial
    assert previous and all(p.read_bytes() == saved for p, saved in previous.items())
    config.write_bytes(b"")
    launch("Game Boy: Probe (1) (-)")
    assert (tmp / "clock-in-game").read_text().strip() == "720"
    before = config.read_bytes()
    assert b'input_player1_up = "up"' in before, "clean RetroArch changes were lost"
    # Real pinned frontend must retain a user key sorted after xmb_font and
    # the exact relative include, not just survive synthetic fault writes.
    (home / "local.cfg").write_text('flip_include_probe = "keep"\n')
    before = before.replace(b'input_player1_up = "up"\n', b'')
    config.write_bytes(before + b'zz_flip_custom = "keep"\n#include "local.cfg"\n')
    launch("Game Boy: Probe (1) (-)")
    before = config.read_bytes()
    assert b'input_player1_up = "up"' in before and (tmp / "flip-app/config-written").exists()
    assert b'zz_flip_custom = "keep"' in before and b'#include "local.cfg"' in before
    saved = [home / "saves" / name / "Probe (1).srm", home / "states" / name / "Probe (1).state.auto"]
    snapshot = [path.read_bytes() for path in saved]
    (tmp / "crash").touch()
    launch("RETROARCH STOPPED: SIGNAL 11")
    (tmp / "crash").unlink()
    assert config.read_bytes() == before
    config.write_bytes(before + b'video_driver = "sd')
    launch("Check DATA/RetroArch/retroarch.cfg")
    assert not (tmp / "helper-pid").exists() and config.read_bytes() == before + b'video_driver = "sd'
    assert [path.read_bytes() for path in saved] == snapshot
    config.write_bytes(before)
    print("PASS: empty config recovery, clean save, silent short write, crash and damaged input")
    launch("CPU SPEED COULD NOT BE SET", fault="partial-set")
    assert not (tmp / "helper-pid").exists()
    clock.write_text("720\n")
    launch("CPU CLOCK NOT RESTORED; RESTART", fault="stale-lease", clock_after="720")
    assert not (tmp / "helper-pid").exists()
    unchanged = config.stat()
    launch("Game Boy: Probe (1) (-)", fault="restore-once")
    assert config.stat().st_ino == unchanged.st_ino and config.read_bytes() == before
    assert (tmp / "clock-in-game").read_text().strip() == "720"
    print("PASS: failed boost rollback, stale clock lease rejection, and transient restore retry")
    config.write_text(config.read_text().replace('savestate_auto_load = "false"', 'savestate_auto_load = "true"'))
    before = config.read_bytes()
    profiles.write_text(f"[{name}]\ncore=gearboy\naspect=fill\n[core:gearboy]\ncpu_mhz=720\n")
    launch("Game Boy: Probe (1) (-)")
    assert config.read_bytes() == before
    assert "Auto-loading save state" in (tmp / "log").read_text()
    assert "game.cfg" in (tmp / "log").read_text()
    assert (home / "saves" / name / "Probe (1).srm").read_bytes()[1] == 0x42
    assert (home / "states" / name / "Probe (1).state.auto").stat().st_size
    recent = data / ".flip-recent-v1"
    assert recent.read_text() == name + "\n"
    console = sp.run([helper, "--app=terminal"], text=True, capture_output=True, timeout=15)
    assert console.returncode == 0 and recent.read_text() == name + "\n"
    flag = data / ".flip-autostart"
    flag.touch()
    launch("Game Boy: Probe (1) (-)", boot=True)
    assert config.read_bytes() == before and flag.exists()
    assert "Auto-loading save state" not in (tmp / "log").read_text()
    assert "gearboy_libretro.so" in (tmp / "log").read_text()
    print("PASS: direct boot after Terminal, same profile, no state load or config change")
    protected = (rom, profiles, flag, recent, config, home / "saves" / name / "Probe (1).srm",
                 home / "states" / name / "Probe (1).state.auto")
    original = [path.read_bytes() for path in protected]
    if arm:
        os.environ["STALL_BEFORE_EXEC"] = "1"
        launch("GAME SCRIPT DID NOT START", boot=True, recovery=True)
        del os.environ["STALL_BEFORE_EXEC"]
        assert not (tmp / "helper-pid").exists()
    (tmp / "crash").touch()
    launch("RETROARCH STOPPED: SIGNAL 11")
    launch("RETROARCH STOPPED: SIGNAL 11", boot=True, recovery=True)
    assert (tmp / "clock-in-game").read_text().strip() == "720"
    (tmp / "crash").unlink()
    if os.getuid():  # Privileged test runners can read even mode 000.
        profiles.chmod(0)
        launch("CANNOT READ GAMES.INI", boot=True, recovery=True)
        assert not (tmp / "helper-pid").exists()
        profiles.chmod(0o600)
        config.chmod(0)
        launch("Check DATA/RetroArch/retroarch.cfg", boot=True, recovery=True)
        assert not config.stat().st_mode & 0o777
        config.chmod(0o600)
    (tmp / "gearboy_libretro.so").unlink()
    launch("gearboy core missing", boot=True, recovery=True)
    assert [path.read_bytes() for path in protected] == original
    print("PASS: real exec/return PID, MTP lock, ARM926 RetroArch/SRAM/savestate/override, error and signal recovery")
