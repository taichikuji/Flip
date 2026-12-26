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
    swap[1052:1056] = b"SWAP"
    swap[-10:] = b"SWAPSPACE2"
    legacy_swap = bytearray(swap)
    legacy_swap[1052:1060] = b"FLIPSWAP"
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
    seed(mbr, pristine, legacy_swap)
    assert run("swap", True) == f"{swap_start} 524288\n"
    with image.open("rb") as file:
        file.seek(swap_start * sector)
        assert file.read(page) == legacy_swap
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

    for offset in (1024, 1028, 1032, 1036, 1052, 1056, 1060, page - 1):
        unrelated = bytearray(swap)
        unrelated[offset] ^= 0x40
        seed(mbr, pristine, unrelated)
        run("swap", False)
        unchanged(mbr, pristine)
    print("PASS: orphaned/backup FAT preserved; only Flip's swap header is accepted")

    compact = bytearray(mbr)
    compact[440:444] = b"FLPC"
    tail = bytearray(pristine)
    tail[:sector] = fat
    tail[6 * sector:7 * sector] = fat
    seed(compact, tail, b"X" * page)
    assert run("probe", True) == "compact\n"
    for action in ("swap", "prepare", "activate", "finish"):
        run(action, False)
    unchanged(compact, tail)
    with image.open("r+b") as file:
        file.seek(data_start * sector + page)
        file.write(b"preserve after the guard span")
    run("initialize", True)
    unchanged(mbr, pristine)
    with image.open("rb") as file:
        file.seek(swap_start * sector)
        assert file.read(page) == swap
        file.seek(data_start * sector + page)
        assert file.read(29) == b"preserve after the guard span"
    assert run("probe", True) == "new\n"
    assert run("swap", True) == f"{swap_start} 524288\n"
    assert run("prepare", True) == "reboot\n"
    run("initialize", False)

    # A reset before the MBR commit is safe to retry; a live P4 is not.
    seed(compact, pristine)
    assert run("probe", True) == "compact\n"
    run("initialize", True)
    compact_pending = bytearray(compact)
    compact_pending[494:510] = pending[494:510]
    for code in (0xDA, 0x0C):
        compact_pending[498] = code
        seed(compact_pending, pristine)
        for action in ("probe", "initialize", "swap"):
            run(action, False)
        unchanged(compact_pending, pristine)
    print("PASS: compact initialization writes only the checked headers and cannot reset an existing P4")
