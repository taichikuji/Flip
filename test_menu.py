#!/usr/bin/env python3
"""Exercise the actual menu with ARM32 evdev records, without powering off."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

UP, DOWN, A, B = 103, 108, 56, 29


def key(code, value=1):
    return struct.pack("<IIHHi", 0, 0, 1, code, value)


def sync(code):
    return struct.pack("<IIHHi", 0, 0, 0, code, 0)


select_restart = key(DOWN) + key(A)
select_shutdown = key(UP) + key(A)

cases = {
    "audio is explicit and does not request power": (key(A), "audio"),
    "restart requires confirmation": (select_restart + key(DOWN) + key(A), "reboot"),
    "shutdown requires confirmation": (select_shutdown + key(DOWN) + key(A), "poweroff"),
    "A on default Cancel": (select_restart + key(A), ""),
    "B cancels": (select_restart + key(DOWN) + key(B), ""),
    "repeats and releases ignored": (
        select_restart + key(DOWN) + key(A, 2) + key(A, 0), ""
    ),
    "drop before synchronization cannot confirm": (
        select_restart + key(UP) + sync(3) + key(A) + sync(0), ""
    ),
}
with tempfile.TemporaryDirectory() as temp:
    events = Path(temp, "events")
    for title, (data, expected) in cases.items():
        events.write_bytes(data)
        result = subprocess.run(
            [*sys.argv[1:], "--preview", str(events)],
            capture_output=True, text=True, check=True,
        )
        actions = [line for line in result.stdout.splitlines()
                   if line in ("poweroff", "reboot", "audio")]
        assert actions == ([expected] if expected else []), (title, result.stdout)
        assert "FLIP dev5" in result.stdout, (title, result.stdout)
        print(f"PASS: {title}")

    header = b"P6\n320 240\n255\n"
    active = bytes.fromhex("d9ec86")
    inactive = bytes.fromhex("faf9e9")
    for mode, highlighted in (("audio", 0), ("restart", 1), ("shutdown", 2), ("confirm", 1)):
        frame = Path(temp, f"{mode}.ppm")
        subprocess.run([*sys.argv[1:], "--frame", mode, str(frame)], check=True)
        data = frame.read_bytes()
        assert data.startswith(header) and len(data) == len(header) + 320 * 240 * 3
        for row, y in enumerate((106, 156) if mode == "confirm" else (104, 141, 178)):
            offset = len(header) + (y * 320 + 200) * 3
            assert data[offset:offset+3] == (active if row == highlighted else inactive)
        print(f"PASS: framebuffer preview {mode}")
