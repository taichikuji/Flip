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


cases = {
    "restart requires confirmation": (key(A) + key(DOWN) + key(A), "reboot"),
    "shutdown requires confirmation": (
        key(DOWN) + key(A) + key(DOWN) + key(A), "poweroff"
    ),
    "A on default Cancel": (key(A) + key(A), ""),
    "B cancels": (key(A) + key(DOWN) + key(B), ""),
    "repeats and releases ignored": (
        key(A) + key(DOWN) + key(A, 2) + key(A, 0), ""
    ),
    "drop before synchronization cannot confirm": (
        key(A) + key(UP) + sync(3) + key(A) + sync(0), ""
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
                   if line in ("poweroff", "reboot")]
        assert actions == ([expected] if expected else []), (title, result.stdout)
        assert "FLIP dev2" in result.stdout, (title, result.stdout)
        print(f"PASS: {title}")
