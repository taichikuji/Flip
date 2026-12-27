"""Reject malformed input before exec, including corruption after the ELF."""
import io
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile


def member(name, data):
    header = f"{name+'/':16}0           0     0     100644  {len(data):<10}`\n"
    assert len(header) == 60
    return header.encode() + data + b'\n' * (len(data) % 2)


def package(extra=None, link=b"exec=/mnt/apps/demo/app", damage=False):
    data = io.BytesIO()
    with tarfile.open(fileobj=data, mode="w:gz", format=tarfile.USTAR_FORMAT) as tar:
        for folder in ("mnt", "mnt/apps", "mnt/apps/demo", "mnt/gmenu2x",
                       "mnt/gmenu2x/sections"):
            item = tarfile.TarInfo(folder)
            item.type = tarfile.DIRTYPE
            tar.addfile(item)
        for path, content in [("mnt/gmenu2x/sections/demo.lnk", link),
                              ("mnt/apps/demo/app", b"#!/bin/sh\ntouch bad")]:
            item = tarfile.TarInfo(path)
            item.size = len(content)
            tar.addfile(item, io.BytesIO(content))
        if extra:
            item = tarfile.TarInfo(extra)
            if extra.endswith("symlink"):
                item.type = tarfile.SYMTYPE
                item.linkname = "/tmp"
            if extra.endswith("bomb"):
                item.size = 8 * 1024**2
            tar.addfile(item, io.BytesIO(bytes(item.size)))
    payload = data.getvalue()
    if damage:
        payload = payload[:-8] + bytes(8)
    return (b"!<arch>\n" + member("control.tar.gz", b"unused") +
            member("data.tar.gz", payload) + member("debian-binary", b"2.0\n"))


binary = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as work:
    subprocess.run([binary], cwd=work, check=True, timeout=5)
for ipk, reason in [
    (b"bad", "Expected ar"),
    (package(), "ARM EABI5"),
    (package("mnt/apps/demo/symlink"), "Links"),
    (package("mnt/apps/demo/app"), "Duplicate"),
    (package("mnt/../escape"), "Unsafe"),
    (package("/absolute"), "Unsafe"),
    (package("mnt/bomb"), "8 MiB"),
    (package(damage=True), "Corrupt"),
    (package(link=b"exec=/bin/sh"), "Expected exec"),
    (package(link=b"exec=/mnt/apps/demo/app\nparams=;touch bad"), "Unsupported argument"),
]:
    with tempfile.TemporaryDirectory() as work:
        path = Path(work) / "test.ipk"
        path.write_bytes(ipk)
        result = subprocess.run([binary, path], cwd=work, capture_output=True,
                                text=True, timeout=5)
        assert result.returncode == 1 and reason in result.stderr, result
        assert not list(Path(work).rglob("bad"))
print("PASS: IPK bounds, paths, links, duplicate, CRC, arguments and non-ELF")
