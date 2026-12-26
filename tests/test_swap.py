"""Exercise the image layout and swapon decision without any real block device."""
from pathlib import Path
import os
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from build import (BOOT_SECTORS, DATA_HEADER_BYTES, ROOT_LBA, SECTOR,
                   SWAP_PAGE, SWAP_SECTORS, write_disk)

with tempfile.TemporaryDirectory() as work:
    tmp = Path(work)
    boot, system = tmp / "boot", tmp / "system"
    with boot.open("wb") as fd:
        fd.truncate(BOOT_SECTORS * SECTOR)
    for mib in (128, 320):
        with system.open("wb") as fd:
            fd.truncate(mib * 1024**2)
        image = tmp / f"card-{mib}.img"
        inputs = (bytes(510) + b"\x55\xaa", bytes(2047 * SECTOR),
                  boot, system, system.stat().st_size, tmp)
        with patch.dict(os.environ, FLIP_COMPACT="0"):
            write_disk(image, *inputs)
        (tmp / "swap.img").unlink()
        start = ROOT_LBA + mib * 2048
        with image.open("rb") as fd:
            mbr = fd.read(SECTOR)
            assert mbr[440:444] == b"FLPA" and mbr[494:510] == bytes(16)
            assert mbr[482] == 0x82
            assert struct.unpack_from("<II", mbr, 486) == (start, SWAP_SECTORS)
            fd.seek(start * SECTOR)
            header = fd.read(SWAP_PAGE)
            assert header[-10:] == b"SWAPSPACE2"
            assert header[1052:1068] == b"SWAP" + bytes(12)
            assert struct.unpack_from("<III", header, 1024) == (1, SWAP_SECTORS // 8 - 1, 0)
            data_start = (start + SWAP_SECTORS) * SECTOR
            fd.seek(data_start)
            # Simulate what flashing overwrites on a reused card; bytes
            # beyond the image's EOF retain the previous card contents.
            old_header = bytearray(b"\xff" * 4096)
            written = fd.read(4096)
            old_header[:len(written)] = written
            assert old_header == bytes(4096), "flash left stale DATA header bytes"
        assert image.stat().st_size == data_start + DATA_HEADER_BYTES
        image2 = tmp / f"compact-{mib}.img"
        with patch.dict(os.environ):
            os.environ.pop("FLIP_COMPACT", None)
            write_disk(image2, *inputs)
        assert image2.stat().st_size == start * SECTOR
        with image2.open("rb") as fd:
            compact_mbr = fd.read(SECTOR)
        assert compact_mbr[:440] == mbr[:440] and compact_mbr[440:444] == b"FLPC"
        assert compact_mbr[444:] == mbr[444:]
        assert not (tmp / "swap.img").exists()
    print("PASS: default standard and parity images end before P3 with identical extents")
    print("PASS: full images clear the DATA guard span after swap")

    source = (ROOT / "rootfs/etc/flip-swap").read_text()
    entries = (ROOT / "rootfs/etc/inittab").read_text().splitlines()
    assert entries.index("::sysinit:/etc/flip-init") < entries.index("::sysinit:/etc/flip-swap") < entries.index("::sysinit:/etc/flip-data")
    for path, name in (("/proc/cmdline", "cmdline"), ("/dev/mmcblk0p3", "mmcblk0p3"),
                       ("/sys/class/block/mmcblk0p3", "sys"), ("/bin/flip-storage", "flip-storage"),
                       ("/bin/busybox", "busybox"), ("/etc/flip-checkpoint", "flip-checkpoint")):
        source = source.replace(path, str(tmp / name))
    source = source.replace('[ -b "$disk" ]', '[ -f "$disk" ]')
    for name, body in (("flip-storage", 'printf "%s" "$GEOMETRY"'),
                       ("busybox", 'printf "%s\n" "$*" >> calls; exit "$SWAPON_RC"'),
                       ("flip-checkpoint", 'printf "%s\n" "$*" >> log')):
        stub = tmp / name
        stub.write_text("#!/bin/sh\n" + body + "\n")
        stub.chmod(0o755)
    (tmp / "sys").mkdir()
    (tmp / "mmcblk0p3").touch()
    (tmp / "sys/start").write_text("280576\n")
    (tmp / "sys/size").write_text("524288\n")
    for root, geometry, rc, called in (("mmcblk0p2", "280576 524288", "0", True),
                                        ("mmcblk0p2", "", "0", False),
                                        ("mmcblk0p2", "280577 524288", "0", False),
                                        ("mmcblk0p2", "280576 524287", "0", False),
                                        ("mmcblk0p2", "280576 524288", "1", True),
                                        ("sda2", "280576 524288", "0", False)):
        (tmp / "cmdline").write_text(f"root=/dev/{root} ro\n")
        for name in ("log", "calls"):
            (tmp / name).write_text("")
        subprocess.run(["sh", "-c", source], cwd=tmp, check=True,
                       env={"GEOMETRY": geometry, "SWAPON_RC": rc, "PATH": "/bin:/usr/bin"})
        assert (tmp / "calls").read_text() == (f"swapon {tmp}/mmcblk0p3\n" if called else "")
        assert ("SWAP: enabled" in (tmp / "log").read_text()) == (called and rc == "0")
    print("PASS: boot only activates the checked P3; invalid swap cannot block boot")
