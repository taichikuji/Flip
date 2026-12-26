"""Boot the compact bundle normally three times. All writes stay in new card copies."""
import hashlib
import json
import os
from pathlib import Path
import subprocess as sp
import sys
import time

image, kernel, out = map(Path, sys.argv[1:])
out = out.resolve()
out.mkdir()
swap = 137 << 20
data = swap + (256 << 20)


def read_at(offset, size):
    with card.open("rb") as f:
        f.seek(offset)
        return f.read(size)


def fat(offset, path):
    result = sp.run(["mtype", "-i", f"{card}@@{offset}", "::" + path],
                    stdout=sp.PIPE, stderr=sp.DEVNULL)
    return result.stdout if not result.returncode else b""


def wait(check, why):
    deadline = time.monotonic() + 150
    while not check():
        if proc.poll() is not None or time.monotonic() > deadline:
            raise TimeoutError(why)
        time.sleep(0.3)


def send(name, **args):
    print(json.dumps({"execute": name, "arguments": args}), file=proc.stdin, flush=True)
    for line in proc.stdout:
        reply = json.loads(line)
        if "error" in reply:
            raise RuntimeError(reply)
        if "return" in reply:
            return
    raise EOFError(name)


def snap(name):
    send("screendump", filename=str(out / (name + ".ppm")))


def keys(*names):
    for key in names:
        send("send-key", keys=[{"type": "qcode", "data": key}], **{"hold-time": 90})
        time.sleep(0.55)


def welcome_visible():
    # The first progress dot and the handheld body share the accent color.
    snap("welcome")
    image = (out / "welcome.ppm").read_bytes()
    header = b"P6\n320 240\n255\n"
    if not image.startswith(header):
        return False

    def pixel(x, y):
        pos = len(header) + 3 * (320 * y + x)
        return image[pos:pos + 3]

    return pixel(265, 12) == pixel(222, 130) != pixel(277, 12) and pixel(222, 130) != pixel(0, 0)


def setup():
    wait(welcome_visible, "welcome")
    time.sleep(1)
    keys("alt", "alt", "alt")
    time.sleep(2)
    snap("confirmation")
    assert read_at(440, 4) == b"FLPC" and read_at(494, 16) == bytes(16)
    assert read_at(swap, 4096) == read_at(data, 4096) == bytes(4096)
    assert b"Adding " not in serial.read_bytes()
    print("Before final A, P3 header blank and P4 absent", flush=True)
    keys("alt")
    wait(lambda: read_at(498, 1) == b"\x0c", "final DATA partition")
    time.sleep(4)
    snap("ready")
    assert read_at(440, 4) == b"FLPA" and read_at(498, 1) == b"\x0c"
    assert read_at(swap + 1052, 16) == b"SWAP" + bytes(12)
    assert read_at(data + 71, 11) == b"DATA       "
    assert read_at(swap + 4086, 10) == b"SWAPSPACE2"
    assert read_at(data + 82, 8) == b"FAT32   "


def normal_boot(n):
    wait(lambda: b"Adding 262140k swap on /dev/mmcblk0p3" in serial.read_bytes(), "P3")
    time.sleep(5)
    snap(f"home{n}")
    if n == 2:
        keys("alt", "down", "alt")  # Apps > Explorer
        time.sleep(1.5)
        keys("shift", "alt", "ret")  # X, filename 1, Start
        time.sleep(1)
        keys("alt", "right", "alt", "right", "alt", "shift")  # 123 and LF
        snap("editor")
        keys("ret")
        time.sleep(1)
        snap("saved")
        keys("ctrl")
        time.sleep(1.5)
        keys("ctrl")
    keys("ret")  # Start > Shut down
    time.sleep(1)
    keys("down", "alt")
    wait(lambda: b"System halted" in serial.read_bytes() or b"Power down" in serial.read_bytes(),
         "clean shutdown")


with image.open("rb") as source:
    print("Image", hashlib.file_digest(source, "sha256").hexdigest(), flush=True)
card = image
for n in (1, 2, 3):
    previous, card = card, out / f"{n}.img"
    serial = out / f"{n}.uart"
    args = [sys.executable, Path(__file__).with_name("boot.py"), previous, "--kernel", kernel,
            "--size-mib", "512", "--display", "none", "--save-card", card,
            "--serial-log", serial, "--qmp-stdio"]
    if os.environ.get("QEMU_DATA"):
        args += ["--qemu-data", os.environ["QEMU_DATA"]]
    with sp.Popen(args, stdin=sp.PIPE, stdout=sp.PIPE, text=True) as proc:
        try:
            assert "QMP" in json.loads(proc.stdout.readline())
            send("qmp_capabilities")
            if n == 1:
                setup()
            else:
                normal_boot(n)
        finally:
            if proc.poll() is None:
                try:
                    send("quit")
                except (EOFError, BrokenPipeError):
                    pass
    assert b"Adding 262140k swap on /dev/mmcblk0p3" in serial.read_bytes()
    sp.run(["mdir", "-i", f"{card}@@{1 << 20}", "::/.flip-welcomed"], check=True,
           stdout=sp.DEVNULL)
    if n > 1:
        content = fat(data, "1")
        assert content == b"123\n"
        print(f"Boot {n}, DATA/1", hashlib.sha256(content).hexdigest(), flush=True)
print("PASS: confirmed setup, active swap, clean shutdown and persistence")
