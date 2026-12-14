#!/usr/bin/env python3
"""Exercise the launcher with ARM32 events and the boot entry with fake UIs."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

LEFT, RIGHT, A, B, HOME = 105, 106, 56, 29, 97
BIN = sys.argv[1:]


def event(code, value=1, kind=1):
    return struct.pack("<IIHHi", 0, 0, kind, code, value)


def check_launch(directory):
    events = directory / "events"
    cases = (
        (
            "centre blanks and wakes without opening settings",
            event(HOME) + event(A) + event(HOME, 2) + event(HOME, 0)
            + event(HOME) + event(A),
            ["page SETTINGS focus", "brightness 0", "brightness 3",
             "settings", "page SETTINGS focus"],
        ),
        (
            "brightness steps do not include off; B returns to home",
            event(RIGHT) + event(A) + event(LEFT) * 4 + event(RIGHT) * 6 + event(B),
            ["page SETTINGS focus", "page DISPLAY focus", "page DISPLAY open",
             "brightness 2", "page DISPLAY open", "brightness 1", "page DISPLAY open",
             "page DISPLAY open", "page DISPLAY open", "brightness 2", "page DISPLAY open",
             "brightness 3", "page DISPLAY open", "brightness 4", "page DISPLAY open",
             "brightness 5", "page DISPLAY open", "page DISPLAY open", "page DISPLAY open",
             "page DISPLAY focus"],
        ),
        (
            "events dropped by evdev do not act until sync",
            event(3, 0, 0) + event(HOME) + event(0, 0, 0) + event(A),
            ["page SETTINGS focus", "settings", "page SETTINGS focus"],
        ),
    )
    for name, sequence, expected in cases:
        events.write_bytes(sequence)
        result = subprocess.run([*BIN, "--preview", str(events)], check=True,
                                capture_output=True, text=True)
        assert result.stdout.splitlines() == expected, (name, result.stdout)
        print(f"PASS: {name}")

    frame = directory / "home.ppm"
    subprocess.run([*BIN, "--frame", "home", str(frame)], check=True)
    pixels = frame.read_bytes()
    header = b"P6\n320 240\n255\n"
    assert pixels.startswith(header) and len(pixels) == len(header) + 320 * 240 * 3

    def pixel(x, y):
        pos = len(header) + (y * 320 + x) * 3
        return pixels[pos:pos + 3]

    assert pixel(20, 90) == bytes.fromhex("d9ec86")
    assert pixel(130, 90) == bytes.fromhex("485b50")
    for i in range(5):
        assert pixel(268 + i * 6, 20) == bytes.fromhex("d9ec86" if i < 4 else "485b50")
    assert pixel(257, 16) == bytes.fromhex("182720")
    for mode, sample, color in (
        ("home-empty", (256, 19), "d9ec86"),
        ("home-unknown", (280, 19), "faf9e9"),
        ("home-charging", (257, 16), "d9ec86"),
    ):
        subprocess.run([*BIN, "--frame", mode, str(frame)], check=True)
        pixels = frame.read_bytes()
        assert pixel(*sample) == bytes.fromhex(color), mode
    print("PASS: active bars, low, unknown and charging states render distinctly")


def check_handoff(directory):
    launcher, menu, flag, brightness = [directory / name for name in
                                         ("launcher", "menu", "flag", "brightness")]
    brightness.write_text("0\n")
    menu.write_text("#!/bin/sh\necho tools\n")
    launcher.write_text("#!/bin/sh\necho launcher\nexit 1\n")
    menu.chmod(0o755)
    launcher.chmod(0o755)
    text = Path(__file__).with_name("rootfs").joinpath("etc/flip-home").read_text()
    for old, new in (("/bin/flip-launcher", launcher), ("/bin/flip-menu", menu),
                     ("/run/flip-launcher-attempted", flag),
                     ("/sys/class/backlight/backlight/brightness", brightness)):
        text = text.replace(old, str(new))
    entry = directory / "flip-home"
    entry.write_text(text)

    def start():
        return subprocess.run(["sh", str(entry)], capture_output=True, text=True)

    result = start()
    assert result.returncode == 1 and result.stdout == "launcher\n"
    result = start()
    assert result.returncode == 0 and result.stdout == "tools\n"
    assert brightness.read_text() == "5\n"
    print("PASS: failed launcher is attempted once; recovery restores dark display")

    flag.unlink()
    launcher.unlink()
    result = start()
    assert result.returncode == 0 and result.stdout == "tools\n" and not flag.exists()
    print("PASS: missing launcher falls back to tools without consuming attempt")

    launcher.write_text("#!/bin/sh\necho launcher\n")
    launcher.chmod(0o755)
    flag.mkdir()
    result = start()
    assert result.returncode == 0 and result.stdout == "tools\n"
    print("PASS: launcher does not start when an attempt cannot be recorded")


with tempfile.TemporaryDirectory() as temp:
    check_launch(Path(temp))
    check_handoff(Path(temp))
