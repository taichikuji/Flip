"""Produce a test image by replacing one boot file in a verified base ZIP."""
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


def package(base, payload, out, *, base_hash=BASE, base_image=BASE_IMAGE,
            image_name=IMAGE, member="flip-v90.dtb"):
    with base.open("rb") as f:
        if digest(f) != base_hash:
            raise ValueError("input must be the expected published ZIP")
    replacement = payload.read_bytes()
    if member == "flip-v90.dtb":
        valid = replacement[:4] == bytes.fromhex("d0 0d fe ed") and 40 <= len(replacement) < 0x50000
    elif member == "zImage":
        valid = replacement[0x24:0x28] == bytes.fromhex("18 28 6f 01") and len(replacement) < 0x80C00000 - 0x80008000
    else:
        raise ValueError("unsupported boot file")
    if not valid:
        raise ValueError(f"{member}: invalid magic or size")
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as work:
        image = Path(work) / image_name
        with ZipFile(base) as archive, archive.open(base_image) as src, image.open("wb") as target:
            shutil.copyfileobj(src, target)
        start = 2048 * 512
        end = start + 16384 * 512
        with image.open("rb") as f:
            mbr = f.read(512)
            if mbr[440:444] != b"FLP8" or mbr[510:] != b"\x55\xaa" or \
                struct.unpack_from("<II", mbr, 454) != (2048, 16384):
                raise ValueError("unexpected boot partition")
        fat = f"{image}@@{start}"
        subprocess.run(["mcopy", "-o", "-i", fat, payload, "::" + member], check=True)
        if subprocess.check_output(["mtype", "-i", fat, "::" + member]) != replacement:
            raise ValueError("boot file readback differs")
        with ZipFile(base) as archive, archive.open(base_image) as src, image.open("rb") as target:
            if src.read(start) != target.read(start):
                raise ValueError("MBR or bootloader changed")
            src.seek(end)
            target.seek(end)
            if digest(src) != digest(target):
                raise ValueError("root filesystem or trailing data changed")
        zipped = image.with_suffix(".zip")
        info = ZipInfo(image_name, (2025, 11, 30, 0, 0, 0))
        info.compress_type = ZIP_DEFLATED
        with ZipFile(zipped, "w") as archive, archive.open(info, "w") as dst, image.open("rb") as src:
            shutil.copyfileobj(src, dst)
        with ZipFile(zipped) as archive:
            if archive.namelist() != [image_name] or archive.testzip() is not None:
                raise ValueError("invalid ZIP")
        for path in (image, zipped):
            delivered = path.replace(out / path.name)
            with delivered.open("rb") as f:
                print(digest(f), delivered)


if __name__ == "__main__":
    package(*(Path(arg).resolve() for arg in sys.argv[1:]))
