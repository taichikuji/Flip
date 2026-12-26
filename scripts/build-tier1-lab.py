#!/usr/bin/env python3
"""Build a local, noncommercial Tier 1 .img. Do not distribute the result."""
import argparse
import hashlib
import lzma
import os
from pathlib import Path
import re
import shutil
import stat
import struct
import subprocess as sp
import tempfile
from zipfile import ZipFile

from build import BOOT_LBA, BOOT_SECTORS, IMG, KIT, RELEASE_SHA, ROOT_LBA, SCRIPTS
from build import DATA_HEADER_BYTES, SECTOR, SWAP_PAGE, SWAP_SECTORS, check_hash

MIX_SHA = "3e96b95c149db285b2986baa8e22c3c1acbb9e9b77f4311d35cf8966381caf15"
GPSP_SHA = "b0235cc22d23420d7cdd496f2bda5a3d4a18bc0bca5aec0d12a04a25c0069f7d"
BASE = ("gambatte", "gearboy", "gpsp")
ADDITIONAL = (
    "fceumm", "quicknes", "snes9x2002", "snes9x2005", "picodrive",
    "mednafen_pce_fast", "pcsx_rearmed", "race", "mednafen_wswan",
    "handy", "stella2014", "pokemini",
)
MAIN_LBA, MAIN_SECTORS = 1323008, 1577472
ROOT_SECTORS = 128 * 2048
FIRST_SYSTEM = ROOT_LBA * SECTOR
FIRST_SWAP = FIRST_SYSTEM + ROOT_SECTORS * SECTOR
END_IMAGE = FIRST_SWAP + SWAP_SECTORS * SECTOR


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def regular(path):
    if not stat.S_ISREG(path.lstat().st_mode):
        raise ValueError(f"{path.name}: expected a regular file")
    return path


def sparse_copy(src, dst, size):
    while size:
        chunk = src.read(min(size, 1024 * 1024))
        if not chunk:
            raise EOFError("truncated image or partition")
        if chunk.count(0) == len(chunk):
            dst.seek(len(chunk), os.SEEK_CUR)
        else:
            dst.write(chunk)
        size -= len(chunk)


def extract_mix(path, work):
    base = work / "base.img"
    with lzma.open(path, "rb") as src, base.open("xb") as dst:
        sparse_copy(src, dst, END_IMAGE)
        if src.read(1):
            raise ValueError("unexpected dev24 Mix image length")
        dst.truncate(END_IMAGE)
    with base.open("rb") as src:
        mbr = src.read(SECTOR)
        entries = [
            (mbr[off], mbr[off + 4], *struct.unpack_from("<II", mbr, off + 8))
            for off in (446, 462, 478)
        ]
        if (
            mbr[440:444] != b"FLPA"
            or mbr[494:510] != bytes(16)
            or mbr[510:] != b"\x55\xaa"
            or entries != [
                (0x80, 0x0B, BOOT_LBA, BOOT_SECTORS),
                (0, 0x83, ROOT_LBA, ROOT_SECTORS),
                (0, 0x82, FIRST_SWAP // SECTOR, SWAP_SECTORS),
            ]
        ):
            raise ValueError("expected fresh dev24 Mix MBR with no DATA")
        src.seek(FIRST_SWAP)
        swap = src.read(SWAP_PAGE)
        if swap[-10:] != b"SWAPSPACE2" or swap[1052:1068].rstrip(b"\0") not in (b"SWAP", b"FLIPSWAP"):
            raise ValueError("expected SWAP header")
        src.seek(FIRST_SYSTEM)
        partition = work / "base.squashfs"
        with partition.open("xb") as dst:
            sparse_copy(src, dst, ROOT_SECTORS * SECTOR)
            dst.truncate(ROOT_SECTORS * SECTOR)
    root = work / "root"
    sp.run(["unsquashfs", "-processors", "2", "-no-progress", "-d", root, partition],
           check=True, umask=0o022)
    partition.unlink()
    return base, root


def restore_selected(path, work, records):
    main, restored = work / "main.btrfs", work / "restored"
    restored.mkdir()
    with ZipFile(path) as archive, archive.open(IMG) as src:
        mbr = src.read(SECTOR)
        if mbr[510:] != b"\x55\xaa" or struct.unpack_from("<II", mbr, 502) != (MAIN_LBA, MAIN_SECTORS):
            raise ValueError("unexpected Beta 2 MUSL MAIN partition")
        src.seek(MAIN_LBA * SECTOR)
        with main.open("xb") as dst:
            sparse_copy(src, dst, MAIN_SECTORS * SECTOR)
            dst.truncate(MAIN_SECTORS * SECTOR)
    core_names = "|".join(re.escape(key) for key in ADDITIONAL)
    info_names = "|".join(re.escape(records[key][4]) for key in ADDITIONAL)
    regex = rf"^/(|[.]retroarch(|/cores(|/({core_names})_libretro[.]so)|/core_info(|/({info_names})_libretro[.]info)))$"
    sp.run(["btrfs", "restore", "--path-regex", regex, main, restored],
           check=True, umask=0o022)
    main.unlink()
    return restored / ".retroarch"


def install_cores(root, restored, records):
    cores = root / "usr/lib/libretro"
    meta = root / "usr/share/libretro"
    if {entry.name for entry in cores.iterdir()} != {f"{key}_libretro.so" for key in BASE}:
        raise ValueError("unexpected dev24 Mix core set")
    catalog = []
    for key in (*BASE, *ADDITIONAL):
        row = records[key]
        title, formats, digest, info, info_digest = row[1:6]
        core = cores / f"{key}_libretro.so"
        metadata = meta / f"{key}_libretro.info"
        if key in BASE:
            check_hash(regular(core), GPSP_SHA if key == "gpsp" else digest)
            check_hash(regular(metadata), info_digest)
        else:
            core_source = regular(restored / "cores" / core.name)
            info_source = regular(restored / "core_info" / f"{info}_libretro.info")
            check_hash(core_source, digest)
            check_hash(info_source, info_digest)
            shutil.copyfile(core_source, core)
            shutil.copyfile(info_source, metadata)
            core.chmod(0o644)
            metadata.chmod(0o644)
        catalog.append("\t".join((key, title, formats)))
    if {entry.name for entry in cores.iterdir()} != {f"{key}_libretro.so" for key in (*BASE, *ADDITIONAL)}:
        raise ValueError("unexpected Tier 1 core set")
    (meta / "systems").write_text("\n".join(catalog) + "\n")
    shutil.copyfile(SCRIPTS / "consoles.tsv", meta / "consoles")


def overlay_launcher(root, work):
    if sp.check_output(["zig", "version"], text=True).strip() != "0.15.2":
        raise ValueError("Zig 0.15.2 must be installed on PATH")
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(work / "zig-cache"),
               ZIG_LOCAL_CACHE_DIR=str(work / "zig-local"))
    sources = "launcher games apps app-profile keypad battery theme screen".split()
    sp.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s",
            "-Os", "-static", "-s", "-Wall", "-Wextra", "-Werror",
            *(KIT / "src" / f"{name}.c" for name in sources),
            "-o", root / "bin/flip-launcher"], check=True, env=env, umask=0o022)
    for name in ("flip-game", "retroarch.cfg"):
        shutil.copyfile(KIT / "rootfs/etc" / name, root / "etc" / name)
    shutil.copytree(KIT / "rootfs/etc/flip-retroarch", root / "etc/flip-retroarch",
                    dirs_exist_ok=True)
    notice = root / "usr/share/licenses/retroarch"
    (notice / "TIER1-LOCAL-ONLY.txt").write_text(
        "Tier 1 experiment only. Personal, noncommercial use. Do not distribute.\n"
        "Additional binaries/metadata: pinned MiyooCFW 2.0.0 Beta 2 MUSL archive.\n"
        "Snes9x 2002/2005 and PicoDrive have noncommercial restrictions.\n"
        "See the exact source pins and terms in Beta2.md and beta2-sources.tsv.\n"
        "These notices are not a complete corresponding-source submission.\n"
        "No separate user ROM or BIOS files added. Stock Snes9x and RACE contain embedded data.\n"
        "See TIER1-REDISTRIBUTION.md. Not a Flip release.\n"
    )
    for name in ("Beta2.md", "beta2-sources.tsv"):
        shutil.copyfile(KIT / "licenses" / name, notice / name)
    shutil.copyfile(KIT / "docs/TIER1-REDISTRIBUTION.md", notice / "TIER1-REDISTRIBUTION.md")
    for name in ("TIER1-LOCAL-ONLY.txt", "Beta2.md", "beta2-sources.tsv", "TIER1-REDISTRIBUTION.md"):
        (notice / name).chmod(0o644)


def build(mix, beta2, output):
    if output.suffix != ".img" or output.exists() or output.is_symlink() or not output.parent.is_dir():
        raise ValueError("output must be a new .img file in an existing directory")
    for path, digest in ((mix, MIX_SHA), (beta2, RELEASE_SHA)):
        check_hash(regular(path), digest)
    records = {row[0]: row for line in (SCRIPTS / "beta2.tsv").read_text().splitlines()
               if (row := line.split("\t"))}
    with tempfile.TemporaryDirectory(prefix=".flip-tier1-", dir=output.parent) as temp:
        work = Path(temp)
        base, root = extract_mix(mix, work)
        restored = restore_selected(beta2, work, records)
        install_cores(root, restored, records)
        overlay_launcher(root, work)
        system = work / "tier1.squashfs"
        sp.run(["mksquashfs", root, system, "-comp", "lz4", "-b", "65536", "-all-root",
                "-noappend", "-no-progress", "-processors", "2", "-all-time", "1703980800",
                "-mkfs-time", "1703980800"], check=True, umask=0o022)
        if system.stat().st_size > FIRST_SWAP - FIRST_SYSTEM:
            raise ValueError("rebuilt SYSTEM does not fit the existing partition")
        staged = work / "tier1.img"
        with base.open("rb") as src, system.open("rb") as squash, staged.open("xb") as dst:
            sparse_copy(src, dst, FIRST_SYSTEM)
            sparse_copy(squash, dst, system.stat().st_size)
            src.seek(FIRST_SWAP)
            dst.seek(FIRST_SWAP)
            sparse_copy(src, dst, END_IMAGE - FIRST_SWAP)
            dst.truncate(END_IMAGE + DATA_HEADER_BYTES)
        digest = sha(staged)
        os.link(staged, output)  # Atomic and refuses an existing output, including a symlink.
    print(f"{digest}  {output}")
    print("Local noncommercial test image only. Do not distribute.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mix", type=Path, help="pinned dev24 GBA Mix .img.xz")
    parser.add_argument("beta2", type=Path, help="official MiyooCFW Beta 2 ZIP")
    parser.add_argument("output", type=Path, help="new .img (never a device)")
    args = parser.parse_args()
    try:
        build(args.mix, args.beta2, args.output)
    except (OSError, EOFError, ValueError, sp.CalledProcessError) as error:
        parser.exit(1, f"Tier 1 build failed: {error}\n")


if __name__ == "__main__":
    main()
