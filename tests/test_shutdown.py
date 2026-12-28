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
        "/etc/flip-usb": str(root / "usb"),
        "/etc/flip-data": str(root / "data"),
        "/bin/sync": str(root / "sync"),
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
        for step, check, ok in (("usb", 'test "$FLIP_SHUTDOWN" = 1 || exit 98; ' + verify_clock, usb_ok),
                                ("data", "", unmount_ok),
                                ("sync", f'test "$(cat {backlight})" = 5 || exit 99; ', sync_ok)):
            cmd = root / step
            cmd.write_text(f"#!/bin/sh\n{check}echo {step} >> {trace}\nexit {0 if ok else 1}\n")
            cmd.chmod(0o755)
        fixture.write_text(f"""fake_menu() {{ echo "stage-$2" >> {trace}; }}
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

    marker.touch()
    (root / "usb").write_text("#!/bin/sh\nexit 0\n")
    backlight.write_text("5\n")
    for step in ("usb", "data", "sync"):
        cmd = root / step
        saved = cmd.read_text()
        cmd.write_text("#!/bin/sh\nexec sleep 3\n")
        trace.write_text("")
        run = subprocess.run(["sh", "-c", fixture.read_text().replace("KILL 30", "KILL 1")],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=2.5, check=True)
        assert trace.read_text().endswith("stage-failed\n") and backlight.read_text() == "5\n"
        cmd.write_text(saved)

print("PASS: screen blanks only after clean poweroff; reboot and failed cleanup don't signal safe removal; CPU clock restore is best effort")
