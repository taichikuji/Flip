"""Refuse ambiguous DATA or swap headers without touching a real device."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

allocator = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as work:
    image = Path(work) / "card.img"
    sector, page = 512, 4096
    swap_start, data_start = 280576, 804864
    size = 2_000_000_000
    mbr = bytearray(sector)
    mbr[440:444], mbr[510:] = b"FLPA", b"\x55\xaa"
    for idx, (boot, kind, start, count) in enumerate((
        (0x80, 0x0B, 2048, 16384),
        (0, 0x83, 18432, 262144),
        (0, 0x82, swap_start, 524288),
    )):
        pos = 446 + idx * 16
        mbr[pos], mbr[pos + 4] = boot, kind
        struct.pack_into("<II", mbr, pos + 8, start, count)
    pending = bytearray(mbr)
    pending[498] = 0xDA
    struct.pack_into("<II", pending, 502, data_start, (size // sector - data_start) & ~1)

    swap = bytearray(page)
    struct.pack_into("<III", swap, 1024, 1, 65535, 0)
    swap[1052:1060] = b"FLIPSWAP"
    swap[-10:] = b"SWAPSPACE2"
    fat = bytearray(sector)
    fat[12], fat[71:82], fat[82:90], fat[510:] = 2, b"DATA       ", b"FAT32   ", b"\x55\xaa"
    struct.pack_into("<I", fat, 32, (size // sector - data_start) & ~1)

    def seed(table, data, swap_page=swap):
        with image.open("wb") as file:
            file.write(table)
            file.seek(swap_start * sector)
            file.write(swap_page)
            file.seek(data_start * sector)
            file.write(data)
            file.truncate(size)

    def run(action, success):
        p = subprocess.run([allocator, "--fixture", action, image], capture_output=True, text=True)
        assert p.returncode == (0 if success else 1), (action, p.stdout, p.stderr)
        return p.stdout

    def unchanged(table, data):
        with image.open("rb") as file:
            assert file.read(sector) == table
            file.seek(data_start * sector)
            assert file.read(page) == data

    pristine = bytes(page)
    seed(mbr, pristine)
    assert run("probe", True) == "new\n"
    assert run("swap", True) == f"{swap_start} 524288\n"
    assert run("prepare", True) == "reboot\n"
    with image.open("rb") as file:
        file.seek(data_start * sector)
        assert file.read(page) == pristine

    residual = pristine[:-1] + b"X"
    seed(mbr, residual)
    run("probe", False)
    run("prepare", False)
    unchanged(mbr, residual)

    for offset in (0, 6 * sector):
        data = bytearray(page)
        data[offset:offset + sector] = fat
        seed(mbr, data)
        run("probe", False)
        run("prepare", False)
        unchanged(mbr, data)
        if offset:
            seed(pending, data)
            for action in ("probe", "prepare", "activate", "finish"):
                run(action, False)
            unchanged(pending, data)

    for offset in (1024, 1028, 1032, 1036, 1052, 1060, page - 1):
        unrelated = bytearray(swap)
        unrelated[offset] ^= 0x40
        seed(mbr, pristine, unrelated)
        run("swap", False)
        unchanged(mbr, pristine)
    print("PASS: orphaned/backup FAT preserved; only Flip's swap header is accepted")
