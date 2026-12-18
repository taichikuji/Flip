"""A freshly formatted FAT is valid even while the parent disk cache is stale."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

allocator = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as work:
    image = Path(work) / "card.img"
    total, start = 2_000_000_000 // 512, 804864
    length = (total - start) & ~1
    mbr, fat = bytearray(512), bytearray(512)
    mbr[440:444], mbr[510:512] = b"FLP9", b"\x55\xaa"
    for idx, (boot, kind, offset, sectors) in enumerate((
        (0x80, 0x0B, 2048, 16384),
        (0, 0x83, 18432, 262144),
        (0, 0xDA, start, length),
        (0, 0x82, 280576, 524288),
    )):
        pos = 446 + idx * 16
        mbr[pos], mbr[pos + 4] = boot, kind
        struct.pack_into("<II", mbr, pos + 8, offset, sectors)
    fat[12], fat[82:90], fat[510:512] = 2, b"FAT32   ", b"\x55\xaa"
    struct.pack_into("<I", fat, 32, length)
    env = {**os.environ, "FLIP_TEST_IMAGE": str(image)}

    def seed(partition_type, label):
        mbr[482], fat[71:82] = partition_type, label
        with image.open("wb") as file:
            file.write(mbr)
            file.seek(start * 512)
            file.write(fat)
            file.truncate(total * 512)

    def verify_unchanged(expected_type):
        with image.open("rb") as file:
            mbr[482] = expected_type
            assert file.read(512) == mbr
            file.seek(start * 512)
            assert file.read(512) == fat

    for label in (b"DATA       ", b"FLIPDATA   "):
        seed(0xda, label)
        for action, state in (("probe", "formatted"), ("finish", "ready")):
            result = subprocess.check_output([allocator, action], env=env, text=True)
            assert result.strip() == f"{state} {start} {length}", (label, action, result)
        verify_unchanged(0x0c)
        for action in ("probe", "prepare", "finish"):
            result = subprocess.check_output([allocator, action], env=env, text=True)
            assert result.strip() == f"ready {start} {length}", (label, action, result)
        verify_unchanged(0x0c)

    for partition_type in (0xDA, 0x0C):
        seed(partition_type, b"MYDATA     ")
        for action in ("probe", "prepare", "finish"):
            result = subprocess.run([allocator, action], env=env, capture_output=True)
            assert result.returncode == 1, (partition_type, action, result)
        verify_unchanged(partition_type)
    print("PASS: DATA and legacy FLIPDATA survive finalization; other labels are untouched")
