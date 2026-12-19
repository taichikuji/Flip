#!/usr/bin/env python3
"""Boot an unmodified Flip disk image with the ARM926/32 MiB surrogate board."""
import argparse
from contextlib import ExitStack
import lzma
from pathlib import Path
import struct
import subprocess as sp
import tempfile
import zipfile


def prepare_card(source, target, capacity):
    """Expand a copy to an SD-card size accepted by QEMU. Never write source."""
    with ExitStack() as stack:
        if source.suffix == ".zip":
            archive = stack.enter_context(zipfile.ZipFile(source))
            images = [p for p in archive.infolist() if p.filename.endswith(".img")]
            if len(images) != 1:
                raise ValueError("the ZIP must contain exactly one .img")
            reader = stack.enter_context(archive.open(images[0]))
        elif source.suffix == ".xz":
            reader = stack.enter_context(lzma.open(source, "rb"))
        elif source.suffix == ".img":
            reader = stack.enter_context(source.open("rb"))
        else:
            raise ValueError("use a Flip .img, .img.xz or .zip")

        header = reader.read(512)
        if len(header) != 512 or header[-2:] != b"\x55\xaa":
            raise ValueError("this is not a Flip MBR disk image")
        start, sectors = struct.unpack_from("<II", header, 446 + 16 + 8)
        end = (start + sectors) * 512
        if start != 18432 or sectors not in (128 * 2048, 320 * 2048) or end > capacity:
            raise ValueError("unexpected Flip SYSTEM geometry or image exceeds virtual card")

        file = target.open("x+b")
        try:
            with file:
                file.write(header)
                for data in iter(lambda: reader.read(1024 * 1024), b""):
                    if file.tell() + len(data) > capacity:
                        raise ValueError("image exceeds virtual card")
                    if data.count(0) == len(data):
                        file.seek(len(data), 1)
                    else:
                        file.write(data)
                if file.tell() < end:
                    raise ValueError("truncated SYSTEM partition")
                file.seek(start * 512)
                if file.read(4) == b"hsqs":
                    fs = "squashfs"
                else:
                    file.seek(start * 512 + 65536 + 64)
                    if file.read(8) != b"_BHRfS_M":
                        raise ValueError("SYSTEM is neither SquashFS nor Btrfs")
                    fs = "btrfs"
                file.truncate(capacity)
        except BaseException:
            target.unlink(missing_ok=True)
            raise
        return fs


def main(argv=None, run=sp.call):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--kernel", required=True, type=Path, help="directory made by build-kernel.sh")
    parser.add_argument("--size-mib", choices=(512, 1024, 2048, 4096), type=int, default=2048)
    parser.add_argument("--save-card", type=Path, help="retain the guest's card copy at this new path")
    parser.add_argument("--display", choices=("default", "none"), default="default")
    parser.add_argument("--shell", action="store_true", help="diagnostics: bypass Flip init and open a root UART shell")
    parser.add_argument("--qemu", default="qemu-system-arm")
    parser.add_argument("--qemu-data", type=Path)
    parser.add_argument("--qmp-stdio", action="store_true", help="send the QMP machine monitor over stdin/stdout")
    parser.add_argument("--serial-log", type=Path, help="new file for the virtual UART transcript")
    a = parser.parse_args(argv)
    for required in ("zImage", "versatile-pb.dtb", "filesystem"):
        if not (a.kernel / required).is_file():
            parser.error(f"missing VM kernel file: {a.kernel / required}")
    profile = (a.kernel / "filesystem").read_text().strip()
    if a.save_card and (a.save_card.exists() or a.save_card.is_symlink()):
        parser.error("--save-card must not already exist")
    if a.qmp_stdio and not a.serial_log:
        parser.error("--qmp-stdio requires --serial-log so text does not mix with QMP")
    if a.serial_log and (a.serial_log.exists() or a.serial_log.is_symlink()):
        parser.error("--serial-log must not already exist")

    with tempfile.TemporaryDirectory(prefix="flip-card-") as work:
        card = a.save_card if a.save_card else Path(work) / "card.img"
        try:
            fs = prepare_card(a.image, card, a.size_mib * 1024 * 1024)
        except (ValueError, OSError, zipfile.BadZipFile, lzma.LZMAError) as err:
            parser.error(str(err))
        if profile != fs:
            # The exclusive copy has not booted. Do not retain it after a bad match.
            card.unlink()
            parser.error(f"image uses {fs}; build/load the {fs} VM kernel instead")
        cmd = [a.qemu, "-M", "versatilepb", "-cpu", "arm926", "-m", "32M",
               "-accel", "tcg", "-nic", "none", "-serial",
               f"file:{a.serial_log}" if a.serial_log else "stdio", "-monitor", "none",
               "-kernel", str(a.kernel / "zImage"), "-dtb", str(a.kernel / "versatile-pb.dtb"),
               "-audiodev", "none,id=audio0", "-global", "pl041.audiodev=audio0",
               "-drive", f"if=sd,format=raw,cache=writethrough,file={str(card).replace(',', ',,')}"]
        args = f"console=tty0 console=ttyAMA0,115200 root=/dev/mmcblk0p2 rootfstype={fs} ro rootwait loglevel=7"
        if a.shell:
            args += " init=/bin/sh"
        cmd += ["-append", args]
        if a.display == "none":
            cmd += ["-display", "none"]
        if a.qemu_data:
            cmd += ["-L", str(a.qemu_data)]
        if a.qmp_stdio:
            cmd += ["-qmp", "stdio"]
        return run(cmd)


if __name__ == "__main__":
    raise SystemExit(main())
