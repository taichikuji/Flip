"""Produce an ex4 test image by changing only the board DTB on ex3."""
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

BASE = "fb7a532538cfc99d5e837c2c5f2d8cf160dc21769d789ff531db61f0be679f55"
BASE_IMAGE = "Flip-v90-dev11-ex3.img"
IMAGE = "Flip-v90-dev11-ex4.img"


def digest(f):
    return hashlib.file_digest(f, "sha256").hexdigest()


def package(base, dtb, out):
    with base.open("rb") as f:
        if digest(f) != BASE:
            raise ValueError("input must be the published dev11-ex3 ZIP")
    board = dtb.read_bytes()
    if board[:4] != bytes.fromhex("d0 0d fe ed") or not 40 <= len(board) < 0x50000:
        raise ValueError("invalid or oversized board DTB")
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as work:
        image = Path(work) / IMAGE
        with ZipFile(base) as archive, archive.open(BASE_IMAGE) as src, image.open("wb") as target:
            shutil.copyfileobj(src, target)
        start = 2048 * 512
        end = start + 16384 * 512
        with image.open("rb") as f:
            mbr = f.read(512)
            if mbr[440:444] != b"FLP8" or mbr[510:] != b"\x55\xaa" or \
                struct.unpack_from("<II", mbr, 454) != (2048, 16384):
                raise ValueError("unexpected dev11-ex3 boot partition")
        fat = f"{image}@@{start}"
        subprocess.run(["mcopy", "-o", "-i", fat, dtb, "::flip-v90.dtb"], check=True)
        if subprocess.check_output(["mtype", "-i", fat, "::flip-v90.dtb"]) != board:
            raise ValueError("board DTB readback differs")
        with ZipFile(base) as archive, archive.open(BASE_IMAGE) as src, image.open("rb") as target:
            if src.read(start) != target.read(start):
                raise ValueError("MBR or bootloader changed")
            src.seek(end)
            target.seek(end)
            if digest(src) != digest(target):
                raise ValueError("root filesystem or trailing data changed")
        zipped = image.with_suffix(".zip")
        info = ZipInfo(IMAGE, (2025, 11, 30, 0, 0, 0))
        info.compress_type = ZIP_DEFLATED
        with ZipFile(zipped, "w") as archive, archive.open(info, "w") as dst, image.open("rb") as src:
            shutil.copyfileobj(src, dst)
        with ZipFile(zipped) as archive:
            if archive.namelist() != [IMAGE] or archive.testzip() is not None:
                raise ValueError("invalid ZIP")
        for path in (image, zipped):
            delivered = path.replace(out / path.name)
            with delivered.open("rb") as f:
                print(digest(f), delivered)


if __name__ == "__main__":
    package(*(Path(arg).resolve() for arg in sys.argv[1:]))
