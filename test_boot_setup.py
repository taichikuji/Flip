#!/usr/bin/env python3
"""Check when the boot screens appear without touching any device."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).parent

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
    else echo "$MODE 280576 262144"; fi ;;
  prepare) echo prepare >> actions; echo reboot ;;
  finish) echo finish >> actions ;;
esac
'''),
        "/bin/reboot": executable("reboot", 'echo reboot >> actions\n'),
        "/sbin/mkfs.fat": executable("mkfs", 'echo mkfs >> actions; touch formatted\n'),
    }
    script = (ROOT / "rootfs/etc/flip-data").read_text()
    for old, new in paths.items():
        script = script.replace(old, str(new))
    # This fixture replaces block/character devices and mount with inert files.
    script = script.replace("[ -b", "[ -f").replace("[ -c", "[ -f")
    script = script.replace("mount -t vfat", "mock_mount -t vfat")
    script = "mock_mount() { echo mount >> actions; }\nsync() { :; }\n" + script

    for mode, expected in {
        "new": ["screen welcome", "marker", "screen prepare", "prepare", "reboot"],
        "blank": ["screen format", "mkfs", "mount", "finish"],
        "ready": ["mount", "finish"],
        "invalid": [],
    }.items():
        (root / "actions").write_text("")
        (root / "formatted").unlink(missing_ok=True)
        result = subprocess.run(["sh", "-eu", "-c", script], cwd=root,
                                env={"MODE": mode}, capture_output=True, check=True)
        assert not result.stdout
        assert (root / "actions").read_text().splitlines() == expected
        print(f"PASS: boot setup screen and no unsolicited console logs ({mode})")

    marker = root / ".flip-welcomed"
    assert marker.is_file() and marker.stat().st_size == 0
    (root / "actions").write_text("")
    subprocess.run(["sh", "-eu", "-c", script], cwd=root,
                   env={"MODE": "new"}, capture_output=True, check=True)
    assert (root / "actions").read_text().splitlines() == ["screen prepare", "prepare", "reboot"]
    print("PASS: empty marker skips the tutorial on a first-stage retry")

    marker.unlink()
    subprocess.run(["sh", "-eu", "-c", script], cwd=root,
                   env={"MODE": "new", "RENDER": "1"}, capture_output=True, check=True)
    assert not marker.exists()
    assert "Flip will restart once." in (root / "tty").read_text()
    print("PASS: text fallback still explains automatic restart")
