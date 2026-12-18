#!/usr/bin/env python3
"""Exercise init's shutdown hook without touching devices or real mounts."""
from pathlib import Path
import subprocess
import tempfile

source = Path(__file__).resolve().parents[1].joinpath("rootfs", "etc/flip-shutdown").read_text()
with tempfile.TemporaryDirectory() as name:
    root = Path(name)
    trace, marker, backlight, clock = (root / n for n in ("trace", "poweroff", "backlight", "clock"))
    for path, replacement in {
        "/etc/flip-usb": "fake_usb",
        "/etc/flip-data": "fake_data",
        "/bin/sync": "fake_sync",
        "/bin/flip-menu": "fake_menu",
        "/run/flip-poweroff-requested": str(marker),
        "/sys/class/backlight/backlight/brightness": str(backlight),
        "/sys/kernel/flip_cpu_clock/rate": str(clock),
    }.items():
        source = source.replace(path, replacement)
    fixture = root / "shutdown"
    for off, usb_ok, unmount_ok, sync_ok, error, clock_mode in (
        (True, True, True, True, None, "file"),
        (True, False, True, True, "failed", "file"),
        (True, True, False, True, "failed", "absent"),
        (True, True, True, False, "failed", "file"),
        (False, True, True, True, None, "file"),
        (False, False, True, True, None, "file"),
        (True, True, True, True, None, "unwritable"),
    ):
        marker.unlink(missing_ok=True)
        if off:
            marker.touch()
        backlight.write_text("5\n")
        trace.write_text("")
        clock.unlink(missing_ok=True)
        if clock_mode == "file":
            clock.write_text("720\n")
        if clock_mode == "unwritable":
            clock.mkdir()
        verify_clock = f'test "$(cat {clock})" = 0 || exit 97;' if clock_mode == "file" else ""
        fixture.write_text(f"""fake_usb() {{ test "$FLIP_SHUTDOWN" = 1 || exit 98; {verify_clock} echo usb >> {trace}; return {0 if usb_ok else 1}; }}
fake_data() {{ echo data >> {trace}; return {0 if unmount_ok else 1}; }}
fake_sync() {{ test "$(cat {backlight})" = 5 || exit 99; echo sync >> {trace}; return {0 if sync_ok else 1}; }}
fake_menu() {{ echo "stage-$2" >> {trace}; }}
""" + source)
        run = subprocess.run(["sh", fixture], capture_output=True, text=True, check=True)
        if clock_mode == "unwritable":
            assert "Cannot restore CPU clock during shutdown" in run.stderr, run.stderr
            clock.rmdir()
        expected = ["stage-usb", "usb", "stage-data", "data", "stage-sync", "sync"] if off else ["usb", "data", "sync"]
        if not usb_ok:
            expected.remove("data")  # Keep DATA available to a responder that could still write.
        assert trace.read_text().splitlines() == expected + (["stage-" + error] if error else [])
        assert backlight.read_text() == ("0\n" if off and not error else "5\n")

print("PASS: screen blanks only after clean poweroff; reboot and failed cleanup don't signal safe removal; CPU clock restore is best effort")
