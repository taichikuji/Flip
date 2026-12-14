#!/usr/bin/env python3
"""Exercise the actual menu with ARM32 evdev records, without powering off."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

UP, DOWN, LEFT, RIGHT, A, B = 103, 108, 105, 106, 56, 29


def key(code, value=1):
    return struct.pack("<IIHHi", 0, 0, 1, code, value)


def sync(code):
    return struct.pack("<IIHHi", 0, 0, 0, code, 0)


select_restart = key(DOWN) + key(A)
select_shutdown = key(DOWN) * 2 + key(A)
select_usb = key(UP) + key(A)

cases = {
    "opening audio does not play": (key(A), []),
    "starts at 5 and adjusts both ways": (
        key(A) + key(A) + key(RIGHT) + key(A) + key(LEFT) + key(LEFT) + key(A),
        ["audio 5", "audio 6", "audio 4"],
    ),
    "bounded and retained when returning": (
        key(A) + key(LEFT) * 12 + key(A) + key(RIGHT) * 12 + key(A)
        + key(B) + key(A) + key(A),
        ["audio 0", "audio 10", "audio 10"],
    ),
    "hold, release and dropped volume events ignored": (
        key(A) + key(RIGHT, 2) + key(LEFT, 0) + sync(3) + key(LEFT) + sync(0) + key(A),
        ["audio 5"],
    ),
    "leaving audio returns to main menu": (
        key(A) + key(B) + select_restart + key(DOWN) + key(A), "reboot",
    ),
    "opening USB does not enable a gadget": (select_usb, []),
    "can select serial, files, off, then save diagnostics": (
        select_usb + key(A) + (key(DOWN) + key(A)) * 3,
        ["/etc/flip-usb " + mode for mode in ("serial", "files", "off", "log")],
    ),
    "B returns to system without starting USB": (
        select_usb + key(B) + select_usb, [],
    ),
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
                   if line in ("poweroff", "reboot") or line.startswith(("audio ", "/etc/flip-usb "))]
        assert actions == (expected if isinstance(expected, list) else [expected] if expected else []), (title, result.stdout)
        assert "FLIP dev9" in result.stdout, (title, result.stdout)
        print(f"PASS: {title}")

    header = b"P6\n320 240\n255\n"
    active = bytes.fromhex("d9ec86")
    inactive = bytes.fromhex("faf9e9")
    for mode, highlighted in (("audio", 0), ("restart", 1), ("shutdown", 2), ("confirm", 1), ("usb", 0)):
        frame = Path(temp, f"{mode}.ppm")
        subprocess.run([*sys.argv[1:], "--frame", mode, str(frame)], check=True)
        data = frame.read_bytes()
        assert data.startswith(header) and len(data) == len(header) + 320 * 240 * 3
        for row, y in enumerate((106, 156) if mode == "confirm" else (101, 130, 159, 188)):
            offset = len(header) + (y * 320 + 200) * 3
            assert data[offset:offset+3] == (active if row == highlighted else inactive)
        print(f"PASS: framebuffer preview {mode}")

    audio_frame = Path(temp, "volume.ppm")
    subprocess.run([*sys.argv[1:], "--frame", "audio-test", str(audio_frame)], check=True)
    data = audio_frame.read_bytes()
    assert data.startswith(header) and len(data) == len(header) + 320 * 240 * 3
    for step in range(10):
        offset = len(header) + (140 * 320 + 24 + 28 * step) * 3
        assert data[offset:offset+3] == (active if step < 5 else bytes.fromhex("c6ceba"))
    print("PASS: framebuffer shows five active volume steps")
