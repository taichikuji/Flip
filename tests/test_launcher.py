#!/usr/bin/env python3
"""Exercise the launcher with ARM32 events and the boot entry with fake UIs."""
import os
import select as io_select
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

LEFT, RIGHT, A, B, HOME, START = 105, 106, 56, 29, 97, 28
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
            "Games returns to its Home tile and can reopen",
            event(RIGHT) + event(A) + event(B) + event(RIGHT) + event(A)
            + event(A) + event(B) + event(RIGHT),
            ["page SETTINGS focus", "page APPS focus", "page APPS open",
             "page APPS focus", "page GAMES focus", "run Games",
             "page GAMES focus", "run Games",
             "page GAMES focus", "page SETTINGS focus"],
        ),
        (
            "Start opens power only on a fresh press with the screen on",
            event(START) + event(START, 2) + event(HOME) + event(START)
            + event(HOME) + event(RIGHT) + event(A) + event(START),
            ["page SETTINGS focus", "power", "page SETTINGS focus",
             "brightness 0", "brightness 3", "page APPS focus", "page APPS open",
             "power", "page APPS focus"],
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

    # Each tile gets exactly its background and one ink, selected or not.
    for state, selected in (("home", 0), ("home-apps", 1), ("home-games", 2)):
        subprocess.run([*BIN, "--frame", state, str(frame)], check=True)
        pixels = frame.read_bytes()
        for tile, center in enumerate((56, 160, 264)):
            expected = {"d9ec86", "182720"} if tile == selected else {"485b50", "faf9e9"}
            colors = {pixel(x, y).hex() for y in range(90, 130)
                      for x in range(center - 24, center + 25)}
            assert colors == expected, (state, tile, colors)
    subprocess.run([*BIN, "--frame", "home", str(frame)], check=True)
    pixels = frame.read_bytes()
    print("PASS: icons use exactly two colors in each tile")
    normal = pixels
    subprocess.run([*BIN, "--frame", "home-data-refused", str(frame)], check=True)
    pixels = frame.read_bytes()
    top = len(header) + 200 * 320 * 3
    bottom = len(header) + 207 * 320 * 3
    assert pixels[:top] == normal[:top] and pixels[bottom:] == normal[bottom:]
    assert pixels[top:bottom] != normal[top:bottom]
    print("PASS: DATA refusal is visible on Home without crowding controls")
    pixels = normal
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



def check_apps(directory):
    apps = directory / "apps"
    apps.mkdir()
    (apps / "Demo With Spaces.SH").write_text("#!/bin/sh\n# flip-title: My Demo\nexit 0\n")
    (apps / "Other.sh.txt").touch()
    (apps / "Alias.sh").symlink_to("Demo With Spaces.SH")
    events = directory / "apps-events"
    x, down = 42, 108  # The V90's X button is KEY_LEFTSHIFT.
    events.write_bytes(event(RIGHT) + event(A) + event(down) * 3 + event(x) + event(B)
                       + event(A, 2) + event(A) + event(B))
    result = subprocess.run([*BIN, "--preview-apps", str(events), str(apps)],
                            check=True, capture_output=True, text=True)
    assert result.stdout.splitlines() == [
        "page SETTINGS focus", "page APPS focus", "app Music []", "app Explorer [/explorer]", "app Terminal [/terminal]",
        "app My Demo [Demo With Spaces.SH]", "apps help",
        "app My Demo [Demo With Spaces.SH]", "run Demo With Spaces.SH",
        "app My Demo [Demo With Spaces.SH]", "page APPS focus",
    ], result.stdout

    # Select opens app-specific options; favorites and cursor survive a new scan.
    (apps / "Demo With Spaces.txt").write_text("Demo manual")
    select = 1  # V90 Select produces KEY_ESC.
    events.write_bytes(event(RIGHT) + event(A) + event(select) + event(down)
                       + event(A) + event(B) + event(B) + event(select) + event(A) + event(B))
    result = subprocess.run([*BIN, "--preview-apps", str(events), str(apps)],
                            check=True, capture_output=True, text=True)
    assert result.stdout.splitlines()[2:] == [
        "app My Demo [Demo With Spaces.SH]", "options My Demo 0 regular",
        "options My Demo 1 regular", "manual My Demo: Demo manual",
        "options My Demo 1 regular", "app My Demo [Demo With Spaces.SH]",
        "options My Demo 0 regular", "app My Demo [Demo With Spaces.SH] *",
        "page APPS focus",
    ], result.stdout

    # Ten wrapped rows in a nine-row Help view. Stop at both edges.
    (apps / "Demo With Spaces.txt").write_text(("a" * 24 + " ") * 10)
    events.write_bytes(event(RIGHT) + event(A) + event(select) + event(down)
                       + event(A) + event(down) * 2 + event(103) * 2 + event(B))
    result = subprocess.run([*BIN, "--preview-apps", str(events), str(apps)],
                            check=True, capture_output=True, text=True, timeout=5)
    assert [s for s in result.stdout.splitlines() if s.startswith("scroll")] == [
        "scroll 1", "scroll 0"
    ], result.stdout
    assert result.stdout.endswith("options My Demo 1 favorite\n")

    # Built-in Music, favorites and regular titles form separate runs.
    l1, r1 = 15, 14
    for name in ("1", "2", "alpha", "Beta"):
        (apps / f"{name}.sh").touch()
    (apps / "Z.sh").write_text("# flip-title: Apple\n")
    events.write_bytes(event(RIGHT) + event(A) + event(r1) * 5 + event(down)
                       + event(r1) * 2 + event(l1) * 2)
    result = subprocess.run([*BIN, "--preview-apps", str(events), str(apps)],
                            check=True, capture_output=True, text=True, timeout=5)
    assert [line.split("[")[1].split("]")[0] for line in result.stdout.splitlines()[2:]] == [
        "Demo With Spaces.SH", "", "/explorer", "/terminal", "1.sh", "alpha.sh", "Z.sh", "Beta.sh",
        "Demo With Spaces.SH", "Beta.sh", "alpha.sh",
    ], result.stdout
    for name in ("1", "2", "alpha", "Beta", "Z"):
        (apps / f"{name}.sh").unlink()

    # Page skips five rows. Use a live input fixture to copy a folder after opening Apps.
    for index in range(6):
        (apps / f"Tool {index}.sh").touch()
    fifo = directory / "live-events"
    os.mkfifo(fifo)
    with subprocess.Popen([*BIN, "--preview-apps", str(fifo), str(apps)],
                          stdout=subprocess.PIPE) as launcher:
        with fifo.open("wb", buffering=0) as writer:
            writer.write(event(RIGHT) + event(A) + event(RIGHT))
            assert io_select.select([launcher.stdout], [], [], 5)[0]
            before = b""
            while b"app Tool 1 [Tool 1.sh]" not in before:
                assert io_select.select([launcher.stdout], [], [], 5)[0], before
                chunk = os.read(launcher.stdout.fileno(), 4096)
                assert chunk, before
                before += chunk
            assert b"app My Demo [Demo With Spaces.SH] *" in before
            new = apps / "A New Folder"
            new.mkdir()
            (new / "launch.sh").write_text("exit 0\n")
            writer.write(event(57) + event(down) * 9 + event(A) + event(B))  # Y
        after, _ = launcher.communicate(timeout=5)
        assert b"apps refreshed\napp Tool 1 [Tool 1.sh]" in after, after
        assert b"run A New Folder" in after, after
        assert launcher.returncode == 0
    for script in apps.glob("Tool *.sh"):
        script.unlink()
    (new / "launch.sh").unlink()
    new.rmdir()

    # Even with no SD shortcuts, the built-in app exposes the help screen.
    (apps / "Demo With Spaces.SH").unlink()
    events.write_bytes(event(RIGHT) + event(A) + event(x) + event(B))
    result = subprocess.run([*BIN, "--preview-apps", str(events), str(apps)],
                            check=True, capture_output=True, text=True)
    assert result.stdout.splitlines()[-3:] == ["app Music []", "apps help", "app Music []"]
    package = apps / "Test Package.IPK"
    package.write_bytes(b"unchecked until launch")
    (apps / "Alias.ipk").symlink_to(package)
    events.write_bytes(event(RIGHT) + event(A) + (event(down) + event(A)) * 3)
    result = subprocess.run([*BIN, "--preview-apps", str(events), str(apps)],
                            check=True, capture_output=True, text=True)
    assert "run Explorer" in result.stdout
    assert "run Terminal" in result.stdout
    assert "app Test Package [Test Package.IPK]" in result.stdout, result.stdout
    assert "run Test Package.IPK" in result.stdout, result.stdout
    for mode in ("apps-list", "apps-add", "apps-options", "apps-manual", "apps-result"):
        frame = directory / f"{mode}.ppm"
        subprocess.run([*BIN, "--frame", mode, str(frame)], check=True)
        assert len(frame.read_bytes()) == len(b"P6\n320 240\n255\n") + 320 * 240 * 3
    print("PASS: Apps lists shortcuts, X opens help, and B returns to the selected app")



def check_handoff(directory):
    launcher, menu, flag, brightness = [directory / name for name in
                                         ("launcher", "menu", "flag", "brightness")]
    brightness.write_text("0\n")
    maximum = directory / "max_brightness"
    maximum.write_text("20\n")
    menu.write_text("#!/bin/sh\necho tools\n")
    launcher.write_text("#!/bin/sh\necho launcher\nexit 1\n")
    menu.chmod(0o755)
    launcher.chmod(0o755)
    text = Path(__file__).resolve().parents[1].joinpath("rootfs", "etc/flip-home").read_text()
    for old, new in (("/bin/flip-launcher", launcher), ("/bin/flip-menu", menu),
                     ("/run/flip-launcher-attempted", flag),
                     ("/sys/class/backlight/backlight/brightness", brightness),
                     ("/sys/class/backlight/backlight/max_brightness", maximum)):
        text = text.replace(old, str(new))
    entry = directory / "flip-home"
    entry.write_text(text)

    def start():
        return subprocess.run(["sh", str(entry)], capture_output=True, text=True)

    result = start()
    assert result.returncode == 1 and result.stdout == "launcher\n"
    result = start()
    assert result.returncode == 0 and result.stdout == "tools\n"
    assert brightness.read_text() == "10\n"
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
    check_apps(Path(temp))
    check_handoff(Path(temp))
