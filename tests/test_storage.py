#!/usr/bin/env python3
"""Exercise the allocator and the stock ARM FAT formatter on sparse image files only."""
from pathlib import Path
import errno
import os
import struct
import subprocess
import sys
import tempfile

image, allocator, qemu, root, mtools = map(Path, sys.argv[1:])
sector = 512
boot_region = 18432 * sector
with image.open("rb") as f:
    mbr = f.read(512)
start, length = struct.unpack_from("<II", mbr, 470)
assert start == 18432 and length in (128*2048, 320*2048)
swap_start = start + length
swap_length = 256 * 2048
data_start = swap_start + swap_length
data_offset = data_start * sector

def cmd(path, action, expected=None, rc=0):
    p = subprocess.run(
        [qemu, "-cpu", "arm926", allocator, "--fixture", action, path],
        capture_output=True, text=True,
    )
    assert p.returncode == rc, (p.returncode, p.stdout, p.stderr)
    if expected is not None:
        assert p.stdout.strip() == expected, p.stdout

def sparse_copy(src, dst, to):
    with src.open("rb") as a, dst.open("r+b") as b:
        end = src.stat().st_size
        i = 0
        while i < end:
            try:
                begin = os.lseek(a.fileno(), i, os.SEEK_DATA)
            except OSError as e:
                if e.errno != errno.ENXIO:  # No more allocated bytes
                    raise
                break
            stop = min(end, os.lseek(a.fileno(), begin, os.SEEK_HOLE))
            a.seek(begin); b.seek(to + begin)
            left = stop - begin
            while left:
                chunk = a.read(min(left, 1024 * 1024))
                assert chunk
                b.write(chunk)
                left -= len(chunk)
            i = stop

with tempfile.TemporaryDirectory() as work:
    tmp = Path(work)
    sentinel = tmp / "keep.txt"
    sentinel.write_bytes(os.urandom(5 * 1024**2 + 127))
    with image.open("rb") as f:
        f.seek(swap_start * sector)
        swap_header = f.read(4096)
    compact = mbr[440:444] == b"FLPC"
    if compact:
        assert image.stat().st_size == swap_start * sector
    else:
        assert swap_header[-10:] == b"SWAPSPACE2"
    initialized = mbr[:440] + b"FLPA" + mbr[444:]
    for size, label in ((2_000_000_000, "DATA"), (16_000_000_000, "DATA"),
                        (64_000_000_000, "DATA"), (2_000_000_000, "FLIPDATA")):
        disk = tmp / "test.img"
        fat = tmp / "fat.img"
        n = (size // sector - data_start) & ~1
        with disk.open("wb") as f:
            f.write(mbr)
            for x, msg in ((8192, b"bootloader stays"), (boot_region, b"root stays")):
                f.seek(x); f.write(msg)
            f.seek(swap_start * sector)
            if compact:
                # A flash stops at SYSTEM and leaves a reused card's tail intact.
                f.write(b"X" * 4096)
                f.seek(data_offset)
                f.write(b"Y" * 4096)
            else:
                f.write(swap_header)
            f.truncate(size // sector * sector)
        if compact:
            cmd(disk, "probe", "compact")
            cmd(disk, "swap", rc=1)
            cmd(disk, "prepare", rc=1)
            cmd(disk, "initialize")
            with disk.open("rb") as f:
                assert f.read(512) == initialized
                f.seek(swap_start * sector)
                swap_header = f.read(4096)
                assert swap_header[-10:] == b"SWAPSPACE2"
                f.seek(data_offset)
                assert f.read(4096) == bytes(4096)
        cmd(disk, "initialize", rc=1)
        cmd(disk, "swap", f"{swap_start} {swap_length}")
        cmd(disk, "probe", "new")
        cmd(disk, "activate", rc=1)
        cmd(disk, "prepare", "reboot")
        cmd(disk, "activate", f"add 4 {data_offset} {n * sector}")
        cmd(disk, "probe", f"blank {data_start} {n}")
        cmd(disk, "prepare", f"blank {data_start} {n}")
        cmd(disk, "finish", rc=1)
        with disk.open("rb") as f:
            staged = f.read(512)
            assert staged[:494] == initialized[:494] and staged[510:] == mbr[510:]
            assert staged[498] == 0xDA
            assert struct.unpack_from("<II", staged, 502) == (data_start, n)
            assert staged[478:494] == mbr[478:494]
            f.seek(swap_start * sector); assert f.read(4096) == swap_header
            f.seek(8192); assert f.read(16) == b"bootloader stays"
            f.seek(boot_region); assert f.read(10) == b"root stays"
        with fat.open("wb") as f:
            f.truncate(n * sector)
        subprocess.run(
            [qemu, "-L", root, "-cpu", "arm926", root / "sbin/mkfs.fat",
             "-I", "-F", "32", "-n", label, "-h", str(data_start), fat], check=True,
        )
        sparse_copy(fat, disk, data_offset)
        fs = f"{disk}@@{data_offset}"
        subprocess.run([mtools / 'mmd', '-i', fs, '::Music', '::ROMs'], check=True)
        subprocess.run([mtools / 'mcopy', '-i', fs, sentinel, '::Music/keep.txt'], check=True)
        with disk.open("rb") as f:
            f.seek(data_offset)
            before = f.read(512)
            assert before[71:82] == label.encode().ljust(11)
        cmd(disk, "probe", f"formatted {data_start} {n}")
        cmd(disk, "finish", f"ready {data_start} {n}")
        cmd(disk, "activate", rc=1)
        cmd(disk, "initialize", rc=1)
        cmd(disk, "swap", f"{swap_start} {swap_length}")
        cmd(disk, "prepare", f"ready {data_start} {n}")
        cmd(disk, "finish", f"ready {data_start} {n}")
        got = subprocess.check_output([mtools / "mtype", "-i", fs, "::Music/keep.txt"])
        assert got == sentinel.read_bytes()
        with disk.open("rb") as f:
            final = f.read(512)
            f.seek(swap_start * sector); assert f.read(4096) == swap_header
            f.seek(data_offset)
            assert f.read(512) == before
        assert [i for i in range(512) if final[i] != staged[i]] == [498]
        print(f"PASS: {size // 1_000_000_000} GB, {label} FAT32, label and 5243007 bytes preserved")
        disk.unlink()
        fat.unlink()

    for desc, sl, replacement in (
        ("unmarked image", slice(440, 444), b"OLD!"),
        ("wrong boot extent", slice(454, 458), struct.pack("<I", 4096)),
        ("foreign swap partition", slice(482, 483), b"\x0c"),
        ("foreign DATA partition", slice(498, 499), b"\x83"),
        ("previous swap layout", slice(440, 444), b"FLP9"),
    ):
        disk = tmp / "reject.img"
        changed = bytearray(mbr)
        changed[sl] = replacement
        with disk.open("wb") as f:
            f.write(changed)
            f.seek(data_offset); f.write(b"sentinel")
            f.truncate(2_000_000_000)
        cmd(disk, "swap", rc=1)
        cmd(disk, "prepare", rc=1)
        cmd(disk, "activate", rc=1)
        with disk.open("rb") as f:
            assert f.read(512) == changed
            f.seek(data_offset); assert f.read(8) == b"sentinel"
        disk.unlink()
        print("PASS: refuses", desc)
