#!/usr/bin/env python3
"""Exercise the actual menu with ARM32 evdev records, without powering off."""
import os
import queue
import struct
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

UP, DOWN, LEFT, RIGHT, A, B = 103, 108, 105, 106, 56, 29


def key(code, value=1):
    return struct.pack("<IIHHi", 0, 0, 1, code, value)


def sync(code):
    return struct.pack("<IIHHi", 0, 0, 0, code, 0)


select_restart = key(DOWN) * 6 + key(A)
select_shutdown = key(DOWN) * 7 + key(A)
select_usb = key(DOWN) * 3 + key(A)

cases = {
    "Sound moves in 5% steps without changing its input behavior": (
        key(DOWN) * 2 + key(A) + key(RIGHT, 2) + key(LEFT) * 15 + key(RIGHT) * 25 + key(B),
        ["volume " + str(i) for i in (*range(45, -1, -5), *range(5, 101, 5))],
    ),
    "Brightness moves in 5% steps, stopping at 5% and 100%": (
        key(DOWN) + key(A) + key(LEFT) * 25 + key(RIGHT) * 25 + key(B),
        ["brightness " + str(n) for n in (*range(55, 0, -5), *range(10, 101, 5))],
    ),
    "Settings Help shows controls and files without running actions": (
        key(DOWN) * 4 + key(A) + key(RIGHT) + key(LEFT) + key(B),
        ["guide 1", "guide 2", "guide 1"],
    ),
    "opening USB does not enable a gadget": (select_usb, []),
    "theme preview cancels and returns to the saved palette": (
        key(A) + key(DOWN) + key(B),
        ["theme preview mono", "theme preview flip", "theme active mono"],
    ),
    "A applies a theme; paging and holding A cannot save twice": (
        key(A) + key(RIGHT) + key(DOWN) + key(A, 2) + key(A) + key(A) + key(B),
        ["theme preview mono", "theme preview dracula", "theme preview everforest",
         "theme saved everforest", "theme active everforest",
         "theme preview everforest", "theme active everforest"],
    ),
    "theme pager wraps without invalid entries": (
        key(A) + key(LEFT) + key(UP) + key(RIGHT) + key(B),
        ["theme preview mono", "theme preview tokyo-night", "theme preview temple",
         "theme preview tokyo-night", "theme active mono"],
    ),
    "can select serial, files, off, then save diagnostics": (
        select_usb + key(A) + (key(DOWN) + key(A)) * 3,
        ["/etc/flip-usb " + mode for mode in ("serial", "files", "off", "log")],
    ),
    "B returns to system without starting USB": (
        select_usb + key(B) + key(A), [],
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
    events.write_bytes(key(DOWN) * 5 + key(A) * 2)
    result = subprocess.run([*sys.argv[1:], "--preview", str(events)], check=True,
                            capture_output=True, text=True)
    assert [line.split()[-1] for line in result.stdout.splitlines()
            if "> Auto-start last played game" in line] == ["Off", "On", "Off"]
    for title, (data, expected) in cases.items():
        events.write_bytes(data)
        result = subprocess.run(
            [*sys.argv[1:], "--preview", str(events)],
            capture_output=True, text=True, check=True,
        )
        actions = [line for line in result.stdout.splitlines()
                   if line in ("poweroff", "reboot") or line.startswith(("/etc/flip-usb ", "theme ", "brightness ", "volume ", "guide "))]
        assert actions == (expected if isinstance(expected, list) else [expected] if expected else []), (title, result.stdout)
        assert "FLIP" in result.stdout and "Test audio" not in result.stdout, (title, result.stdout)
        print(f"PASS: {title}")

    for name, sequence, expected in (
        ("Start begins on Cancel", key(A) + key(DOWN) + key(A), []),
        ("B cancels quick power even with Confirm selected", key(DOWN) + key(B) + key(A), []),
        ("quick power requires a fresh confirmation", key(A, 2) + key(DOWN) + key(A), ["poweroff"]),
    ):
        events.write_bytes(sequence)
        result = subprocess.run([*sys.argv[1:], "--preview-power", str(events)],
                                capture_output=True, text=True, check=True)
        actions = [l for l in result.stdout.splitlines() if l in ("poweroff", "reboot")]
        assert actions == expected and "Shut down?" in result.stdout, (name, result.stdout)
        print(f"PASS: {name}")

    header = b"P6\n320 240\n255\n"
    ink, focus = bytes(3), bytes.fromhex("f5f7f3")
    for mode, highlighted, rows, step in (
        ("settings", 0, 6, 28), ("autostart", 5, 6, 28),
        ("restart", 5, 6, 28), ("shutdown", 5, 6, 28),
        ("confirm", 1, 2, 28), ("usb", 0, 4, 28), ("music-library", 0, 5, 28),
        ("music-options", 1, 2, 28), ("explorer", 1, 3, 26), ("apps-list", 0, 2, 28),
    ):
        frame = Path(temp, f"{mode}.ppm")
        subprocess.run([*sys.argv[1:], "--frame", mode, str(frame)], check=True)
        data = frame.read_bytes()
        assert data.startswith(header) and len(data) == len(header) + 320 * 240 * 3

        def pixel(x, y):
            offset = len(header) + (y * 320 + x) * 3
            return data[offset:offset+3]

        for row in range(rows):
            y = 28 + row * step + 12
            assert pixel(12, y) == (focus if row == highlighted else ink), mode
            assert pixel(310, y) == ink  # no full-width boxes
        assert pixel(13, 225) == focus  # common B badge
        # At the bottom of Settings the focus stays put while the list moves.
        if mode in ("autostart", "restart", "shutdown"):
            top = len(header) + 25 * 320 * 3
            stride = step * 320 * 3
            if mode != "autostart":
                assert data[top:top + 4 * stride] == previous_rows, mode
            previous_rows = data[top + stride:top + 5 * stride]
        if mode == "music-library":
            for y in (174, 195):
                assert any(pixel(x, yy) == focus for x in range(12, 300) for yy in range(y, y+17))
        print(f"PASS: framebuffer preview {mode}")

    removed = Path(temp, "removed.ppm")
    result = subprocess.run([*sys.argv[1:], "--frame", "audio-test", str(removed)])
    assert result.returncode == 2 and not removed.exists()
    print("PASS: audio test is no longer a screen")


    # A repeat and a dropped press must not count. B returns to the prior card.
    events.write_bytes(key(A) + key(A, 2) + key(B) + key(A) + sync(3)
                       + key(A) + sync(0) + key(A) * 2)
    result = subprocess.run([*sys.argv[1:], "--preview-welcome", str(events)],
                            capture_output=True, text=True, check=False)
    assert result.returncode == 1
    assert result.stdout.splitlines() == ["welcome 1", "welcome 2", "welcome 1",
                                          "welcome 2", "welcome 3", "welcome 4"]
    events.write_bytes(events.read_bytes() + key(A))
    result = subprocess.run([*sys.argv[1:], "--preview-welcome", str(events)],
                            capture_output=True, text=True, check=True)
    assert result.stdout.splitlines()[-1] == "welcome 4"
    print("PASS: welcome requires a fresh A per page; only final A completes")
    for page in range(1, 5):
        out = Path(temp, f"welcome-{page}.ppm")
        subprocess.run([*sys.argv[1:], "--frame", f"welcome-{page}", str(out)], check=True)
        assert out.read_bytes().startswith(header)
        print(f"PASS: welcome card {page} renders at 320 by 240")


# A FIFO imitates the V90 keypad: hold sends no events until the release.
with tempfile.TemporaryDirectory() as temp:
    events = Path(temp, "events")
    os.mkfifo(events)
    with subprocess.Popen([*sys.argv[1:], "--preview", str(events)],
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True) as menu:
        changes = queue.Queue()

        def capture():
            for line in menu.stdout:
                if line.startswith("brightness "):
                    changes.put(int(line.split()[1]))

        reader = threading.Thread(target=capture, daemon=True)
        reader.start()
        with events.open("wb", buffering=0) as writer:
            writer.write(key(DOWN) + key(A) + key(RIGHT))
            assert [changes.get(timeout=3) for _ in range(3)] == [65, 70, 75]
            writer.write(key(RIGHT, 0))

            def wait_for_quiet(last):
                # Allow at most one frame that was already queued as we released the key.
                try:
                    last = changes.get(timeout=0.25)
                except queue.Empty:
                    return last
                try:
                    extra = changes.get(timeout=0.25)
                except queue.Empty:
                    return last
                raise AssertionError(f"brightness kept repeating after release/exit: {last}, {extra}")

            last = wait_for_quiet(75)
            writer.write(key(LEFT))
            assert [changes.get(timeout=3) for _ in range(3)] == [last - 5, last - 10, last - 15]
            writer.write(key(B))  # Leaving Settings stops the timer even before key-up.
            wait_for_quiet(last - 15)
        assert menu.wait(timeout=5) == 0, menu.stderr.read()
        reader.join(timeout=1)
    print("PASS: held brightness repeats in both directions and stops after release/exit")
