#!/usr/bin/env python3
"""Check when the boot screens appear without touching any device."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    for name in ("tty", "disk"):
        (root / name).touch()
    (root / "cmdline").write_text("quiet root=/dev/mmcblk0p2 ro\n")
    (root / "start").write_text("804864\n")
    (root / "size").write_text("262144\n")

    def executable(name, body):
        path = root / name
        path.write_text("#!/bin/sh\n" + body)
        path.chmod(0o755)
        return path

    paths = {
        "/proc/cmdline": root / "cmdline",
        "/dev/mmcblk0p4": root / "disk",
        "/dev/tty1": root / "tty",
        "/sys/class/block/mmcblk0p4": root,
        "/run/flip-data": root / "data",
        "/bin/flip-menu": executable("menu", 'case "$1" in --welcome-clean-install) echo "screen clean" ;; *) echo "screen ${2:-welcome}" ;; esac >> actions\nexit "${RENDER:-0}"\n'),
        "/etc/flip-swap": executable("swap", 'echo swap >> actions\n'),
        "/etc/flip-checkpoint": executable("log", """
case "$1" in
  welcome-seen) test -f .flip-welcomed ;;
  welcome-done) : > .flip-welcomed; echo marker >> actions ;;
  *) echo "$1" >> log-lines; if [ "$2" = save ]; then echo "$1" >> reports; fi ;;
esac
"""),
        "/bin/flip-storage": executable("storage", '''
case "$1" in
  probe)
    grep -qx 'FLIPDATA: probe start' log-lines || exit 1
    if [ "$MODE" = invalid ]; then exit 1; fi
    if [ -f formatted ]; then echo "formatted 804864 262144";
    elif [ -f staged ]; then echo "blank 804864 262144";
    else echo "$MODE 804864 262144"; fi ;;
  initialize) echo initialize >> actions; test "${INIT_FAIL:-0}" = 0 ;;
  prepare) echo prepare >> actions; touch staged; echo reboot ;;
  activate) echo activate >> actions; test "${ONLINE:-1}" = 1 ;;
  finish) echo finish >> actions ;;
esac
'''),
        "/run/flip-data.mounted": root / "mounted",
        "/run/flip-data.refused": root / "refused",
        "/etc/flip-profiles": ROOT / "rootfs/etc/flip-profiles",
        "/bin/reboot": executable("reboot", 'echo unexpected-reboot >> actions\n'),
        "/sbin/mkfs.fat": executable("mkfs", '[ "$*" = "-F 32 -n DATA $PWD/disk" ] || exit 1; echo mkfs >> actions; [ "$FAIL_FORMAT" != 1 ] && touch formatted\n'),
    }
    script = (ROOT / "rootfs/etc/flip-data").read_text()
    for old in sorted(paths, key=len, reverse=True):
        new = paths[old]
        script = script.replace(old, str(new))
    # This fixture replaces block/character devices and mount with inert files.
    script = script.replace("[ -b", "[ -f").replace("-c /", "-f /")
    script = script.replace("mount -t vfat", "mock_mount -t vfat")
    script = """
mock_mount() { echo mount >> actions; }
umount() {
    echo unmount >> actions
    if [ "$FAIL_UNMOUNT" = 1 ] && [ ! -f unmount-retried ]; then
        touch unmount-retried
        return 1
    fi
}
sync() { :; }
sleep() {
    if [ "$1" = 3600 ]; then echo waiting-for-switch >> actions; exit 99; fi
    if [ "$1" = 0.1 ]; then
        echo wait >> actions
        if [ -f late ]; then mv late disk; fi
    fi
}
""" + script

    def run(mode, *, online=True, render=True, fail_format=False, valid_geometry=True, fail_unmount=False, fail_initialize=False):
        (root / "actions").write_text("")
        (root / "log-lines").write_text("")
        (root / "reports").write_text("")
        (root / "formatted").unlink(missing_ok=True)
        (root / "staged").unlink(missing_ok=True)
        (root / "mounted").unlink(missing_ok=True)
        (root / "refused").unlink(missing_ok=True)
        (root / "unmount-retried").unlink(missing_ok=True)
        (root / "size").write_text("262144\n" if valid_geometry else "1\n")
        result = subprocess.run(["sh", "-eu", "-c", script], cwd=root,
                                env={"MODE": mode, "ONLINE": str(int(online)),
                                     "INIT_FAIL": str(int(fail_initialize)),
                                     "RENDER": str(int(not render)), "FAIL_FORMAT": str(int(fail_format)), "FAIL_UNMOUNT": str(int(fail_unmount))},
                                capture_output=True, check=False)
        assert not result.stdout
        return result, (root / "actions").read_text().splitlines()

    result, events = run("new")
    assert result.returncode == 99  # The real script waits; only the fixture terminates.
    assert events == ["screen welcome", "marker", "screen prepare", "prepare", "activate",
                      "screen finalize", "mkfs", "mount", "finish", "unmount",
                      "screen ready", "waiting-for-switch"], events
    logs = (root / "log-lines").read_text().splitlines()
    assert logs[:5] == ["FLIPDATA: probe start", "FLIPDATA: probe new",
                        "FLIPDATA: welcome enter", "FLIPDATA: welcome exit=0",
                        "FLIPDATA: preparing data volume"], logs
    assert {p.name for p in (root / "data").iterdir()} == {"Music", "ROMs", "BIOS", "Apps", "Config"}
    print("PASS: fresh setup finishes and unmounts before asking to flip the switch")

    marker = root / ".flip-welcomed"
    assert marker.is_file() and marker.stat().st_size == 0
    for flags in ({"online": False}, {"valid_geometry": False}):
        result, events = run("new", **flags)
        assert result.returncode == 99
        assert events == ["screen prepare", "prepare", "activate", "screen continue",
                          "waiting-for-switch"], events
    print("PASS: cold power cycle is requested without formatting if live P4 is unconfirmed")

    # Compact setup must confirm even if an earlier boot saved the welcome marker.
    result, events = run("compact", render=False)
    assert result.returncode == 99 and events == ["screen clean", "screen retry", "screen welcome", "waiting-for-switch"], events
    result, events = run("compact", fail_initialize=True)
    assert result.returncode == 99 and events == [
        "screen clean", "marker", "screen prepare", "initialize", "screen retry",
        "waiting-for-switch"], events
    result, events = run("compact")
    assert result.returncode == 99 and events == [
        "screen clean", "marker", "screen prepare", "initialize", "swap", "prepare",
        "activate", "screen finalize", "mkfs", "mount", "finish", "unmount",
        "screen ready", "waiting-for-switch"], events
    print("PASS: compact setup confirms before writing and does not format after initialization failure")

    result, events = run("new", fail_format=True)
    assert result.returncode == 99
    assert events[-4:] == ["screen finalize", "mkfs", "screen retry", "waiting-for-switch"], events
    assert (root / "reports").read_text().splitlines() == ["FLIPDATA: setup failed; awaiting power cycle"]
    print("PASS: format failure asks for a retry without finalizing or opening Home")

    result, events = run("new", fail_unmount=True)
    assert result.returncode == 99
    assert events[-5:] == ["unmount", "screen busy", "unmount", "screen ready",
                           "waiting-for-switch"], events
    print("PASS: never asks to cut power while DATA is still mounted")

    for mode, expected in {
        "blank": ["screen format", "mkfs", "mount", "finish"],
        "ready": ["mount"],
        "invalid": [],
    }.items():
        result, events = run(mode)
        assert result.returncode == 0 and events == expected, (mode, events, result.stderr)
        assert (root / "refused").exists() == (mode == "invalid")
        assert bool((root / "reports").read_text()) == (mode == "invalid")
        if mode == "ready":
            assert (root / "log-lines").read_text().splitlines() == [
                "FLIPDATA: probe start", "FLIPDATA: probe ready"]
        print(f"PASS: boot setup screen and no unsolicited console logs ({mode})")

    data = root / "data"
    assert not (data / "Books").exists()
    profile = data / "Config/Apps/terminal.conf"
    games = data / "Config/Games.ini"
    assert profile.is_file() and games.is_file()
    games.write_text("[gb]\ncore=gearboy\n")
    folder = profile.parent / "SD/My Reader.conf"
    folder.write_text("arg=two words\n")
    profile.write_text("title=My terminal\n")
    (root / "disk").rename(root / "late")
    result, events = run("ready")
    assert result.returncode == 0 and events == ["wait", "mount"], events
    (root / "disk").unlink()
    result, events = run("ready")
    assert result.returncode != 0 and events == ["wait"] * 10, events
    assert not (root / "mounted").exists()
    (root / "disk").touch()
    result, events = run("ready", valid_geometry=False)
    assert result.returncode != 0 and not events and not (root / "mounted").exists()
    assert games.read_text() == "[gb]\ncore=gearboy\n"
    print("PASS: delayed DATA mounts, absent or mismatched DATA stays untouched")

    (data / "Apps").rmdir()
    result, events = run("ready")
    assert result.returncode == 0 and events == ["mount"] and (data / "Apps").is_dir()
    assert folder.read_text() == "arg=two words\n"
    assert profile.read_text() == "title=My terminal\n"
    assert games.read_text() == "[gb]\ncore=gearboy\n"
    assert not (data / "Books").exists()
    (data / "Books").mkdir()
    book = data / "Books" / "keep.txt"
    book.write_text("Keep my book")
    result, events = run("ready")
    assert result.returncode == 0 and events == ["mount"] and book.read_text() == "Keep my book"
    print("PASS: ready boot repairs default folders without creating or removing Books")

    (data / "BIOS").rmdir()
    (data / "BIOS").write_text("do not replace")
    result, events = run("ready")
    assert result.returncode == 0 and events == ["mount"] and (root / "mounted").is_file()
    assert (data / "BIOS").read_text() == "do not replace"
    assert "could not repair default folders" in (root / "log-lines").read_text()
    stop = ["sh", "-eu", "-c", script, "flip-data", "stop"]
    result = subprocess.run(stop, cwd=root, env={"FAIL_UNMOUNT": "1"},
                            check=False, capture_output=True)
    assert result.returncode != 0 and (root / "mounted").is_file()
    for _ in range(2):
        result = subprocess.run(stop, cwd=root, env={"FAIL_UNMOUNT": "0"},
                                check=False, capture_output=True)
        assert result.returncode == 0, result.stderr
    assert (root / "actions").read_text().splitlines() == ["mount", "unmount", "unmount"]
    assert not (root / "mounted").exists()
    print("PASS: conflicting DATA name is logged and repeat stop is harmless")
    (data / "BIOS").unlink()

    marker.unlink()
    result, events = run("new", online=False, render=False)
    assert result.returncode == 99 and not marker.exists()
    assert "FLIPDATA: welcome exit=1" in (root / "log-lines").read_text()
    assert "prepare" not in events and "mkfs" not in events, events
    assert "Safe to switch OFF, then ON" in (root / "tty").read_text()
    print("PASS: text fallback tells the user to cycle power, not to wait for a reboot")

    (root / "tty").unlink()
    result, events = run("new")
    assert result.returncode == 99 and events == ["waiting-for-switch"], events
    assert "welcome unavailable: no tty1" in (root / "log-lines").read_text()
    (root / "tty").touch()
    print("PASS: missing tty cannot authorize partition creation")

    # Exercise the actual init order without a real VT, sysfs or module loader.
    init = (ROOT / "rootfs/etc/flip-init").read_text()
    for old, new in (("/dev/tty1", "tty"), ("/dev/snd/", "snd/"),
                     ("/sys/class/", "sys/"), ("[ -c", "[ -f"),
                     ("/etc/flip-checkpoint", ":"), ("/bin/flip-menu", "menu")):
        init = init.replace(old, new)
    result = subprocess.run(["sh", "-c", """
mount() { :; }
hostname() { :; }
modprobe() { echo "load $*"; }
chvt() { echo "vt $*"; }
stty() { :; }
menu() { echo "menu $*"; }
""" + init], cwd=root, check=True, capture_output=True, text=True)
    assert result.stdout.splitlines() == ["load flip-cpu-clock", "load st7789sfb lowcurrent=1", "vt 1"], result.stdout
    print("PASS: tty1 stays in text mode through panel registration")

    # A successful boot must never touch BOOT, even after an earlier failure.
    trace = (ROOT / "rootfs/etc/flip-checkpoint").read_text()
    for old, new in (("/run/flip-boot", "boot"), ("/run/flip-checkpoint.lock", "lock"),
                     ("/run/flip-usb.log", "usb.log"), ("/proc/cmdline", "cmdline")):
        trace = trace.replace(old, new)
    shell = """
mount() { echo mount >> io; }
umount() { echo umount >> io; }
sync() { echo sync >> io; }
busybox() { "$@"; }
dmesg() { echo dmesg >> io; printf '%s\\n' "$1" "$BOOT_DMESG"; }
""" + trace
    def checkpoint(*args):
        subprocess.run(["sh", "-c", shell, "flip-checkpoint", *args], cwd=root,
                       env={"BOOT_DMESG": "first boot"}, check=True, capture_output=True)

    boot = root / "boot"
    io = root / "io"
    for message in ("init", "panel modprobe exit=0", "display setup complete; USB off",
                    "SWAP: enabled on mmcblk0p3 (256 MiB)", "FLIPDATA: probe start", "FLIPDATA: probe ready"):
        checkpoint(message)
    assert not io.exists() and not boot.exists()
    assert "probe ready" in (root / "boot.log").read_text()
    checkpoint("FLIPDATA: format failed")
    checkpoint("FLIPDATA: setup failed; awaiting power cycle", "save")
    assert io.read_text().splitlines() == ["mount", "dmesg", "sync", "umount"]
    checkpoint("init")
    checkpoint("FLIPDATA: probe ready")
    assert "format failed" not in (root / "boot.log").read_text()
    for prefix in ("FLIPBOOT", "FLIPFAIL"):
        assert "FLIPDATA: format failed" in (boot / f"{prefix}.TXT").read_text()
    assert "first boot" in (boot / "FLIPFAIL-DMESG.TXT").read_text()
    assert "first boot" in (boot / "FLIPDMESG.TXT").read_text()
    assert io.read_text().splitlines().count("mount") == 1
    checkpoint("welcome-done")
    checkpoint("welcome-seen")
    (root / "usb.log").write_text("USB snapshot")
    checkpoint("USB log result=0", "usb")
    assert (boot / "FLIPUSB.TXT").read_text() == "USB snapshot"
    assert "format failed" in (boot / "FLIPBOOT.TXT").read_text()
    print("PASS: RAM checkpoints, persistent failures, welcome marker and explicit USB export")
