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
    (root / "start").write_text("280576\n")
    (root / "size").write_text("262144\n")

    def executable(name, body):
        path = root / name
        path.write_text("#!/bin/sh\n" + body)
        path.chmod(0o755)
        return path

    paths = {
        "/proc/cmdline": root / "cmdline",
        "/dev/mmcblk0p3": root / "disk",
        "/dev/tty1": root / "tty",
        "/sys/class/block/mmcblk0p3": root,
        "/run/flip-data": root / "data",
        "/bin/flip-menu": executable("menu", 'echo "screen ${2:-welcome}" >> actions\nexit "${RENDER:-0}"\n'),
        "/etc/flip-checkpoint": executable("log", """
case "$1" in
  welcome-seen) test -f .flip-welcomed ;;
  welcome-done) : > .flip-welcomed; echo marker >> actions ;;
  *) echo "$1" >> log-lines ;;
esac
"""),
        "/bin/flip-storage": executable("storage", '''
case "$1" in
  probe)
    if [ "$MODE" = invalid ]; then exit 1; fi
    if [ -f formatted ]; then echo "formatted 280576 262144";
    elif [ -f staged ]; then echo "blank 280576 262144";
    else echo "$MODE 280576 262144"; fi ;;
  prepare) echo prepare >> actions; touch staged; echo reboot ;;
  activate) echo activate >> actions; test "${ONLINE:-1}" = 1 ;;
  finish) echo finish >> actions ;;
esac
'''),
        "/bin/reboot": executable("reboot", 'echo reboot >> actions\n'),
        "/sbin/mkfs.fat": executable("mkfs", 'echo mkfs >> actions; [ "$FAIL_FORMAT" != 1 ] && touch formatted\n'),
    }
    script = (ROOT / "rootfs/etc/flip-data").read_text()
    for old, new in paths.items():
        script = script.replace(old, str(new))
    # This fixture replaces block/character devices and mount with inert files.
    script = script.replace("[ -b", "[ -f").replace("[ -c", "[ -f")
    script = script.replace("mount -t vfat", "mock_mount -t vfat")
    script = "mock_mount() { echo mount >> actions; }\nsync() { :; }\n" + script

    def run(mode, *, online=True, render=True, fail_format=False, valid_geometry=True):
        (root / "actions").write_text("")
        (root / "formatted").unlink(missing_ok=True)
        (root / "staged").unlink(missing_ok=True)
        (root / "size").write_text("262144\n" if valid_geometry else "1\n")
        result = subprocess.run(["sh", "-eu", "-c", script], cwd=root,
                                env={"MODE": mode, "ONLINE": str(int(online)),
                                     "RENDER": str(int(not render)), "FAIL_FORMAT": str(int(fail_format))},
                                capture_output=True, check=False)
        assert not result.stdout
        return result, (root / "actions").read_text().splitlines()

    result, events = run("new")
    assert result.returncode == 0
    assert events == ["screen welcome", "marker", "screen prepare", "prepare", "activate",
                      "screen before-restart", "mkfs", "mount", "finish", "screen restart", "reboot"], events
    assert all((root / "data" / name).is_dir() for name in ("Music", "ROMs", "Apps"))
    print("PASS: new card gets formatted, mounted, populated and finalized before reboot")

    marker = root / ".flip-welcomed"
    assert marker.is_file() and marker.stat().st_size == 0
    result, events = run("new", online=False)
    assert result.returncode == 0
    assert events == ["screen prepare", "prepare", "activate", "reboot"]
    print("PASS: no formatter runs without live P3; retry skips the welcome")

    result, events = run("new", valid_geometry=False)
    assert result.returncode == 0
    assert events == ["screen prepare", "prepare", "activate", "reboot"]
    print("PASS: mismatched live geometry falls back to reboot without formatting")

    result, events = run("new", fail_format=True)
    assert result.returncode != 0 and events[-2:] == ["screen before-restart", "mkfs"]
    print("PASS: format failure cannot finalize or enter the automatic reboot path")

    for mode, expected in {
        "blank": ["screen format", "mkfs", "mount", "finish"],
        "ready": ["mount"],
        "invalid": [],
    }.items():
        result, events = run(mode)
        assert result.returncode == 0 and events == expected, (mode, events, result.stderr)
        print(f"PASS: boot setup screen and no unsolicited console logs ({mode})")

    marker.unlink()
    result, events = run("new", online=False, render=False)
    assert result.returncode == 0 and not marker.exists()
    assert "Flip will restart once" in (root / "tty").read_text()
    print("PASS: text fallback still explains automatic restart")
