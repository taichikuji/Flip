#!/usr/bin/env python3
"""Exercise init's shutdown hook without touching devices or real mounts."""
from pathlib import Path
import subprocess
import tempfile

source = Path(__file__).resolve().parents[1].joinpath("rootfs", "etc/flip-shutdown").read_text()
with tempfile.TemporaryDirectory() as name:
    root = Path(name)
    trace, marker, backlight = (root / n for n in ("trace", "poweroff", "backlight"))
    for path, replacement in {
        "/etc/flip-usb": "fake_usb",
        "/etc/flip-data": "fake_data",
        "/bin/sync": "fake_sync",
        "/bin/flip-menu": "fake_menu",
        "/run/flip-poweroff-requested": str(marker),
        "/sys/class/backlight/backlight/brightness": str(backlight),
    }.items():
        source = source.replace(path, replacement)
    fixture = root / "shutdown"
    for off, unmount_ok, sync_ok, error in (
        (True, True, True, None),
        (True, False, True, "failed"),
        (True, True, False, "failed"),
        (False, True, True, None),
    ):
        marker.unlink(missing_ok=True)
        if off:
            marker.touch()
        backlight.write_text("5\n")
        trace.write_text("")
        fixture.write_text(f"""fake_usb() {{ test "$FLIP_SHUTDOWN" = 1 || exit 98; echo usb >> {trace}; }}
fake_data() {{ echo data >> {trace}; return {0 if unmount_ok else 1}; }}
fake_sync() {{ test "$(cat {backlight})" = 5 || exit 99; echo sync >> {trace}; return {0 if sync_ok else 1}; }}
fake_menu() {{ echo "stage-$2" >> {trace}; }}
""" + source)
        subprocess.run(["sh", fixture], check=True)
        expected = ["stage-usb", "usb", "stage-data", "data", "stage-sync", "sync"] if off else ["usb", "data", "sync"]
        assert trace.read_text().splitlines() == expected + (["stage-" + error] if error else [])
        assert backlight.read_text() == ("0\n" if off and not error else "5\n")

print("PASS: screen blanks only after clean poweroff; reboot and failed cleanup don't signal safe removal")
