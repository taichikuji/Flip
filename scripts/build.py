#!/usr/bin/env python3
"""Build a test-only raw SD image using the pinned MiyooCFW release hardware files."""
import argparse
import hashlib
import lzma
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
from zipfile import ZipFile
from zlib import crc32

from splash import splash_bmp

SCRIPTS = Path(__file__).resolve().parent
KIT = SCRIPTS.parent
SECTOR = 512
BOOT_LBA, BOOT_SECTORS, ROOT_LBA = 2048, 16384, 18432
SWAP_SECTORS = 256 * 2048
SWAP_PAGE = 4096
DATA_HEADER_BYTES = 4096  # storage.c checks this span, including the FAT32 backup.
RELEASE_SHA = "901aa22f7c672df97cf33c2ec58d594058c64c634b4c050edbc00919453891c7"
BUSYBOX_DEB_SHA = "f1fe993c6f6e36bef6e8bee505d04681661635c4c917e9d33b56984ebd9f9d31"
IMG = "build image (musl)/miyoo-cfw-2.0.0-67298a0_musl-BETAv2.img"
KERNEL_RELEASE = "5.15.141-miyoo-flip"


def run(*args):
    subprocess.run(args, check=True)


def check_hash(path, digest):
    with path.open("rb") as stream:
        actual = hashlib.file_digest(stream, "sha256").hexdigest()
    if actual != digest:
        raise ValueError(f"{path.name}: unexpected SHA-256 {actual}")


def copy_bytes(source, target, size):
    while size:
        chunk = source.read(min(size, 1024 * 1024))
        if not chunk:
            raise EOFError("unexpected end of partition")
        target.write(chunk)
        size -= len(chunk)


def entry(start, length, kind, active=False):
    # Keep DOS CHS values representable; the linear addresses are authoritative.
    def chs(lba):
        cyl, rem = divmod(lba, 255 * 63)
        head, sector = divmod(rem, 63)
        return bytes((head, sector + 1 | (cyl >> 8) << 6, cyl & 255))

    return struct.pack("<B3sB3sII", 128 if active else 0, chs(start),
                       kind, chs(start + length - 1), start, length)


def boot_script(commands):
    # U-Boot legacy script: one component, zero terminator, then shell text.
    data = struct.pack(">II", len(commands), 0) + commands
    header = bytearray(struct.pack(
        ">7I4B32s", 0x27051956, 0, 0, len(data), 0, 0, crc32(data),
        5, 2, 6, 0, b"Flip V90 boot",
    ))
    struct.pack_into(">I", header, 4, crc32(header))
    return header + data


def set_runtime_permissions(root):
    # mksquashfs copies host modes verbatim. After dropping privileges,
    # Music must still traverse / and read the ALSA configuration as UID 1001.
    root.chmod(0o755)
    for path in root.rglob("*"):
        if path.is_symlink():
            continue
        if path.is_dir():
            path.chmod(0o700 if path == root / "root" else 0o755)
        elif path.parent.name in ("bin", "sbin") or path == root / "lib/libc.so":
            path.chmod(0o755)
        elif path.is_relative_to(root / "etc"):
            path.chmod(0o755 if path.parent == root / "etc" and path.name.startswith("flip-") else 0o644)
        elif path.is_relative_to(root / "usr") or path.name == "libgcc_s.so.1":
            path.chmod(0o644)


def configure_backlight(dtc, dtb):
    # Preserve the pinned board tree and PWM period. Only double the level table.
    source = subprocess.check_output([dtc, "-q", "-I", "dtb", "-O", "dts", dtb], text=True)
    old = "brightness-levels = <" + " ".join(f"0x{i:02x}" for i in range(0, 101, 10)) + ">;"
    new = "brightness-levels = <" + " ".join(f"0x{i:02x}" for i in range(0, 101, 5)) + ">;"
    default = "default-brightness-level = <0x05>;"
    if source.count(old) != 1 or source.count(default) != 1:
        raise ValueError("unexpected V90 backlight profile")
    # Keep the original 50% power-on duty cycle (index 10 in the new table).
    updated = source.replace(old, new).replace(default, "default-brightness-level = <0x0a>;")
    subprocess.run([dtc, "-q", "-I", "dts", "-O", "dtb", "-o", dtb, "-"],
                   input=updated, text=True, check=True)


# These three v1.0.0 binaries differ from the stock Beta 2 cores.
REFERENCE_CORES = {
    "gpsp": ("b0235cc22d23420d7cdd496f2bda5a3d4a18bc0bca5aec0d12a04a25c0069f7d", None),
    "picodrive": ("35e0ce6c960410356eed6138e5b8f887c9f3f8d715a329e65b17a8730938d16c",
                  "Sega - PicoDrive (Cyclone + CZ80)"),
    "snes9x2002": ("c1dd2588642009e57c577de8c342c7a65b915a01a7cae2a55792b7a827f268f0",
                   "SNES - Snes9x 2002 (plain cartridges)"),
}


def extract_reference_cores(archive, work, root):
    # Extract an allowlist into scratch space. Never use the reference filesystem as a base.
    system = work / "reference.squashfs"
    with lzma.open(archive) as src, system.open("xb") as dst:
        src.seek(ROOT_LBA * SECTOR)
        copy_bytes(src, dst, 128 * 1024**2)
    notices = Path("usr/share/licenses/retroarch")
    names = ("gpSP-COPYING.txt", "GBA-CANDIDATE.txt")
    # Literal notice directory in the pinned v1.0.0 archive.
    licenses = notices.parent / "dev25"
    reference = work / "reference"
    run("unsquashfs", "-no-progress", "-d", reference, system,
        "usr/lib/libretro/gpsp_libretro.so",
        licenses, *(notices / name for name in names))
    system.unlink()
    shutil.copytree(reference / licenses, root / licenses)
    shutil.copyfile(KIT / "licenses/beta2-sources.tsv", root / notices / "beta2-sources.tsv")
    shutil.copyfile(KIT / "licenses/DejaVu.txt", root / "usr/share/fonts/dejavu/DejaVu.txt")
    for name in names:
        shutil.copyfile(reference / notices / name, root / notices / name)
    return reference / "usr/lib/libretro"


def selected_cores(parity, candidate=False, bundle=False):
    records = [line.split("\t") for line in (SCRIPTS / "beta2.tsv").read_text().splitlines()]
    standard = set((SCRIPTS / "standard-cores.txt").read_text().split())
    if candidate:
        standard.add("gpsp")
    if bundle:
        standard = set((SCRIPTS / "bundle-cores.txt").read_text().split())
    selected = [row for row in records if (parity and not bundle) or row[0] in standard]
    if (bundle or not parity) and {row[0] for row in selected} != standard:
        raise ValueError("unknown selected core")
    return selected


def source_built_cores():
    return (SCRIPTS / "source-built-cores.txt").read_text().split()


def install_games(main, root, work, parity, overrides=None, candidate=False, rebuilt_cores=None):
    games = work / "games"
    games.mkdir()
    bundle = rebuilt_cores is not None
    selected = selected_cores(parity, candidate, bundle)
    rebuilt = rebuilt_cores or {}
    if bundle and (set(rebuilt) != set(source_built_cores()) or not set(rebuilt) <= {r[0] for r in selected}):
        raise ValueError("source-built cores do not match bundle selection")
    # Never extract the stock binaries replaced by verified source builds.
    core_names = "|".join(re.escape(row[0]) for row in selected if row[0] not in rebuilt)
    info_names = "|".join(re.escape(row[4]) for row in selected)
    files = rf"/cores(|/({core_names})_libretro[.]so)|/core_info(|/({info_names})_libretro[.]info)"
    run("btrfs", "restore", "--path-regex",
        rf"^/(|emus(|/retroarch(|/retroarch))|[.]retroarch(|{files}))$", main, games)
    main.unlink()
    if candidate:
        # Build after releasing the large Beta 2 filesystem. Keep its tested frontend.
        overrides = work / "rebuilt"
        run("bash", SCRIPTS / "build-games-from-source.sh", root, overrides)
        (overrides / "gpsp-4MiB_libretro.so").rename(overrides / "gpsp_libretro.so")
        notices = root / "usr/share/licenses/retroarch"
        check_hash(overrides / "gpSP-COPYING.txt",
                   "8177f97513213526df2cf6184d8ff986c675afb514d4e68a404010521b880643")
        shutil.copyfile(overrides / "gpSP-COPYING.txt", notices / "gpSP-COPYING.txt")
        shutil.copyfile(overrides / "BUILD-INFO.txt", notices / "gpSP-BUILD-INFO.txt")
        sources = (KIT / "licenses/beta2-sources.tsv").read_text().splitlines(True)
        (notices / "beta2-sources.tsv").write_text("".join(
            row for row in sources if row.split("\t")[0] in {r[0] for r in selected}))
    frontend = games / "emus/retroarch/retroarch"
    check_hash(frontend, "f85e067ea06738159f8e81827ca34c8326dd13c09422a2e2a91bf31a6a7efdb1")
    frontend.rename(root / "bin/retroarch")
    source = games / ".retroarch"
    target = root / "usr/lib/libretro"
    target.mkdir()
    metadata = root / "usr/share/libretro"
    metadata.mkdir()
    catalog = []
    for key, title, formats, digest, info, info_digest, *_ in selected:
        core = source / "cores" / (key + "_libretro.so")
        if key in rebuilt:
            core = rebuilt[key] / core.name
            if not core.is_file() or core.is_symlink():
                raise ValueError(f"missing rebuilt {key}")
        else:
            check_hash(core, digest)
        if overrides and key in REFERENCE_CORES:
            digest, label = REFERENCE_CORES[key]
            title = label or title
            if key not in rebuilt:
                core.unlink()
                core = overrides / core.name
                check_hash(core, digest)
        core.rename(target / core.name)
        record = source / "core_info" / (info + "_libretro.info")
        check_hash(record, info_digest)
        shutil.copyfile(record, metadata / core.with_suffix(".info").name)
        catalog.append(f"{key}\t{title}\t{formats}\n")
    if any((source / "cores").iterdir()) or len(list(target.iterdir())) != len(selected):
        raise ValueError("Beta 2 core set changed")
    (metadata / "systems").write_text("".join(catalog))
    shutil.copyfile(SCRIPTS / "consoles.tsv", metadata / "consoles")


def write_manifest(output, root, boot, gap, count):
    if len(list((root / "usr/lib/libretro").glob("*_libretro.so"))) != count:
        raise ValueError("unexpected core count")
    with output.open("x") as manifest:
        print(f"{hashlib.sha256(gap).hexdigest()}  pre-BOOT/gap.bin", file=manifest)
        for name in ("zImage", "suniv-f1c100s-miyoo.dtb", "boot.scr"):
            data = subprocess.check_output(["mcopy", "-i", boot, "::" + name, "-"])
            print(f"{hashlib.sha256(data).hexdigest()}  BOOT/{name}", file=manifest)
        for path in sorted(root.rglob("*")):
            if path.is_symlink() or not path.is_file():
                continue
            with path.open("rb") as stream:
                if stream.read(4) != b"\x7fELF":
                    continue
                stream.seek(0)
                digest = hashlib.file_digest(stream, "sha256").hexdigest()
            print(f"{digest}  SYSTEM/{path.relative_to(root)}", file=manifest)


def build(release, busybox, out, menu, storage, launcher, music_source, alsa_headers, zig, kernel, tools, work):
    config = (kernel / "obj/.config").read_text().splitlines()
    if "CONFIG_MULTIUSER=y" not in config:
        raise ValueError("the kernel needs CONFIG_MULTIUSER=y for unprivileged apps")
    if not {"CONFIG_SQUASHFS=y", "CONFIG_SQUASHFS_LZ4=y"}.issubset(config):
        raise ValueError("the kernel needs built-in SquashFS LZ4 to mount SYSTEM")
    if (kernel / "obj/include/config/kernel.release").read_text().strip() != KERNEL_RELEASE:
        raise ValueError("unexpected kernel release")
    with ZipFile(release) as archive, archive.open(IMG) as original:
        mbr = original.read(SECTOR)
        if mbr[510:] != b"\x55\xaa":
            raise ValueError("invalid upstream MBR")
        upstream_boot = struct.unpack_from("<II", mbr, 454)
        upstream_root = struct.unpack_from("<II", mbr, 470)
        if upstream_boot != (BOOT_LBA, BOOT_SECTORS) or upstream_root[0] != ROOT_LBA:
            raise ValueError("unexpected upstream partition layout")

        gap = original.read(BOOT_LBA * SECTOR - SECTOR)
        if gap[8196 - SECTOR:8204 - SECTOR] != b"eGON.BT0":
            raise ValueError("missing upstream SPL signature")

        stock_boot, stock_root = work / "stock.fat", work / "stock.btrfs"
        with stock_boot.open("wb") as stream:
            copy_bytes(original, stream, BOOT_SECTORS * SECTOR)
        with stock_root.open("wb") as stream:
            copy_bytes(original, stream, upstream_root[1] * SECTOR)

        # Beta 2 stores the frontend and cores on MAIN, not its system partition.
        start, length = struct.unpack_from("<II", mbr, 502)
        if (start, length) != (1323008, 1577472):
            raise ValueError("unexpected upstream MAIN layout")
        original.seek(start * SECTOR)
        main = work / "main.btrfs"
        with main.open("wb") as stream:
            copy_bytes(original, stream, length * SECTOR)

    boot = work / "boot.fat"
    with boot.open("wb") as stream:
        stream.truncate(BOOT_SECTORS * SECTOR)
    run("mformat", "-i", boot, "-T", str(BOOT_SECTORS), "-v", "BOOT", "::")
    run("mcopy", "-i", stock_boot, "::suniv-f1c100s-miyoo.dtb", work)
    configure_backlight(kernel / "obj/scripts/dtc/dtc", work / "suniv-f1c100s-miyoo.dtb")
    run("mcopy", "-i", boot, work / "suniv-f1c100s-miyoo.dtb", "::")
    run("mcopy", "-i", boot, kernel / "obj/arch/arm/boot/zImage", "::")
    (work / "boot.scr").write_bytes(boot_script((SCRIPTS / "boot.cmd").read_bytes()))
    run("mcopy", "-i", boot, work / "boot.scr", "::")
    # The inherited U-Boot uses this fixed filename; the content is Flip's.
    (work / "miyoo-splash.bmp").write_bytes(splash_bmp())
    run("mcopy", "-i", boot, work / "miyoo-splash.bmp", "::")
    (work / "console.cfg").write_text("CONSOLE_VARIANT=v90\n##DO_NOT_REMOVE_THIS_LINE##\n")
    run("mcopy", "-i", boot, work / "console.cfg", "::")

    root = work / "root"
    shutil.copytree(KIT / "rootfs", root)
    # Import only matched modules and the small userspace programs Flip calls.
    # The upstream launcher, init scripts and partition contents are not carried over.
    stock_files = (
        r"^/(|sbin(|/mkfs[.]fat)|lib(|/libc[.]so|/libgcc_s[.]so[.]1|/ld-musl-arm[.]so[.]1)"
        r"|usr(|/bin(|/aplay)|/sbin(|/umtprd)|/lib(|/libasound[.]so[.]2(|[.]0[.]0))"
        r"|/share(|/alsa(|/.*))))$"
    )
    run("btrfs", "restore", "-S", "--path-regex", stock_files, stock_root, root)
    # Pinned MiyooCFW musl SDL and shared homebrew dependencies. Keep it
    # private to compatible apps; Flip's launcher and Music never load it.
    compat = root / "usr/lib/flip-miyoo"
    compat.mkdir()
    libraries = (
        "libSDL-1.2.so.0", "libSDL_gfx.so.13", "libSDL_image-1.2.so.0",
        "libjpeg.so.9", "libmpg123.so.0", "libogg.so.0", "libpng16.so.16",
        "libspeex.so.1", "libtiff.so.6", "libts.so.0", "libvorbisidec.so.1",
        "libwebp.so.7", "libz.so.1", "libstdc++.so.6", "libSDL_ttf-2.0.so.0",
        "libfreetype.so.6", "libbz2.so.1.0", "libzip.so.5", "liblzma.so.5", "libxml2.so.2",
    )
    staging_libs = work / "compat"
    staging_libs.mkdir()
    pattern = r"^/(|usr(|/lib(|/(" + "|".join(re.escape(lib) for lib in libraries) + r")([.][0-9]+)*)))$"
    run("btrfs", "restore", "-S", "--path-regex", pattern, stock_root, staging_libs)
    for lib in libraries:
        shutil.copyfile(staging_libs / "usr/lib" / lib, compat / lib)
    (root / "usr/lib/libz.so.1").symlink_to("flip-miyoo/libz.so.1")
    fonts = root / "usr/share/fonts/dejavu"
    fonts.mkdir(parents=True)
    for font in ("DejaVuSans.ttf", "DejaVuSansMono.ttf"):
        shutil.copyfile(tools / "usr/share/fonts/truetype/dejavu" / font, fonts / font)
    shutil.copyfile(tools / "usr/share/doc/fonts-dejavu-core/copyright", fonts / "copyright")
    (root / "mnt").mkdir()
    for folder in ("Music", "Books"):
        (root / "mnt" / folder.lower()).symlink_to("../run/flip-data/" + folder)
    shutil.copytree(kernel / "installed/lib/modules" / KERNEL_RELEASE,
                    root / "lib/modules" / KERNEL_RELEASE, symlinks=True)
    for required in ("lib/ld-musl-arm.so.1", "usr/lib/libasound.so.2", "usr/share/alsa/alsa.conf"):
        if not (root / required).is_file():
            raise ValueError(f"audio dependency missing: {required}")
    for name in ("bin", "sbin", "dev", "proc", "sys", "run", "tmp", "root"):
        (root / name).mkdir(exist_ok=True)
    stock_root.unlink()
    system_mib = int(os.environ.get("FLIP_SYSTEM_MIB", "128"))
    if system_mib not in (128, 320):
        raise ValueError("unexpected SYSTEM size")
    archive = tools / "cores.img.xz"
    parity = system_mib == 320 or archive.is_file()
    notices = root / "usr/share/licenses/retroarch"
    notices.mkdir(parents=True)
    documents = ["RetroArch-GPL-3.0.txt", "alsa-lib-LGPL-2.1.txt",
                 "RetroArch.md", "RetroArch-components.txt"]
    documents += ["libretro-core-info-MIT.txt", "Gambatte-COPYING.txt"]
    overrides = extract_reference_cores(archive, work, root) if archive.is_file() else None
    candidate = os.environ.get("FLIP_CANDIDATE") == "1"
    if candidate:
        if parity:
            raise ValueError("candidate requires the compact three-core profile")
        documents += ["BUSYBOX-COPYRIGHT.txt", "musl-COPYRIGHT.txt", "alsa-utils-GPL-2.0.txt",
                      "umtprd-GPL-3.0.txt"]
    rebuilt = None
    if archive.is_file():
        rebuilt = {}
        pins = {row[0]: row for row in (line.split("\t") for line in
                (KIT / "licenses/beta2-sources.tsv").read_text().splitlines())}
        for key in source_built_cores():
            target = work / f"{key}-source"
            if (SCRIPTS / f"patches/{key}-repair.patch").is_file():
                run("bash", SCRIPTS / "build-core-repair.sh", key, tools / f"{key}.tar.gz", zig, target)
            else:
                run("bash", SCRIPTS / f"build-{key}.sh", tools / f"{key}.tar.gz", zig, target)
            rebuilt[key] = target
            evidence = Path(pins[key][3])
            shutil.copyfile(target / evidence, notices / f"{key}-{evidence.name}")
            if key == "picodrive":
                paths = ["cpu/cz80/readme.txt", "zlib/README",
                         "cpu/cyclone/License-GPLv2.txt", "platform/libpicofe/arm/neon_scale_license.txt"]
                paths += [f"{path}/{notice}" for name, path, _, _, notice in
                          (row.split("\t") for row in (KIT / "licenses/beta2-gitlinks.tsv").read_text().splitlines())
                          if name == key]
                for path in paths:
                    dest = notices / key / path
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(target / path, dest)
            if key == "snes9x2002":
                shutil.copyfile(target / "romdev-IPL-MIT.txt", notices / "romdev-IPL-MIT.txt")
            if key == "bluemsx":
                header = (target / "Src/VideoChips/V9938.c").read_text().split("*/", 1)[0] + "*/\n"
                (notices / "bluemsx-V9938.txt").write_text(header)
        shutil.copyfile(rebuilt["2048"] / "TIC-80.txt", notices / "2048-TIC-80.txt")
        shutil.copyfile(KIT / "docs/external-core-firmware.md", notices / "external-core-firmware.md")
    install_games(main, root, work, parity, overrides, candidate, rebuilt)
    if parity:
        documents.append("Beta2.md")
    if rebuilt:
        selected = {row[0] for row in selected_cores(parity, candidate, True)}
        (notices / "beta2-sources.tsv").write_text("".join(
            row for row in (KIT / "licenses/beta2-sources.tsv").read_text().splitlines(True)
            if row.split("\t")[0] in selected))
        if source_inputs := os.environ.get("FLIP_SOURCE_INPUTS"):
            core_notices = Path(source_inputs) / "notices"
            if {p.name for p in core_notices.iterdir() if p.is_dir()} != selected:
                raise ValueError("staged core notices do not match bundle selection")
            shutil.copytree(core_notices, notices / "cores")
    for name in documents:
        shutil.copyfile(KIT / "licenses" / name, notices / name)

    run(zig, "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
        "-shared", "-fPIC", "-s", "-Wall", "-Wextra", "-Werror", "-I", tools / "usr/include",
        KIT / "src/boot-video.c", "-o", compat / "boot-video.so")
    run(zig, "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
        "-shared", "-fPIC", "-s", "-Wall", "-Wextra", "-Werror",
        KIT / "src/config-save.c", "-o", compat / "config-save.so")
    run(zig, "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
        "-dynamic", "-s", "-Wall", "-Wextra", "-Werror", "-I", tools / "usr/include",
        KIT / "src/homebrew.c", KIT / "src/app-profile.c", KIT / "src/ipk.c", KIT / "src/keypad.c", compat / "libz.so.1",
        "-o", root / "bin/flip-helper")
    run(zig, "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
        "-static", "-s", "-Wall", "-Wextra", "-Werror",
        *(KIT / "src" / (name + ".c") for name in ("explorer", "editor", "screen", "theme", "battery", "keypad")),
        "-o", root / "bin/flip-explorer")
    # No preload helper or SysV message queues on the V90 kernel.
    terminal = work / "st"
    shutil.copytree(tools / "terminal", terminal)
    run("patch", "-d", terminal, "-p1", "-i", SCRIPTS / "st-sdl.patch")
    shutil.copyfile(terminal / "config.def.h", terminal / "config.h")
    run(zig, "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s", "-Os",
        "-dynamic", "-s", "-DMIYOO", '-DVERSION="0.3"', "-I", tools / "usr/include",
        terminal / "st.c", terminal / "keyboard.c", terminal / "font.c",
        compat / "libSDL-1.2.so.0", "-o", root / "bin/st-sdl")
    notices = root / "usr/share/licenses/st-sdl"
    notices.mkdir(parents=True)
    for notice in (terminal / "LICENSE", terminal / "README.md", KIT / "licenses/TIC-80.txt"):
        shutil.copyfile(notice, notices / notice.name)
    run("bash", SCRIPTS / "build-music.sh", music_source.resolve(), alsa_headers.resolve(),
        zig.resolve(), root, work)
    if os.fsencode(work) in (root / "bin/flip-music").read_bytes():
        raise ValueError("Music contains its temporary build path")
    run("dpkg-deb", "-x", busybox, work / "deb")
    shutil.copyfile(work / "deb/usr/bin/busybox", root / "bin/busybox")
    shutil.copyfile(menu, root / "bin/flip-menu")
    shutil.copyfile(launcher, root / "bin/flip-launcher")
    shutil.copyfile(storage, root / "bin/flip-storage")
    for name in ("sh", "setpriv", "sha256sum", "id", "whoami", "pwd", "df", "free", "ps", "mount", "hostname", "echo", "printf", "sleep", "chvt", "cat",
                 "ls", "mkdir", "rmdir", "rm", "umount", "dmesg", "uname", "sync", "poweroff", "reboot", "getty", "od", "stty", "timeout"):
        (root / "bin" / name).symlink_to("busybox")
    for name in ("init", "modprobe"):
        (root / "sbin" / name).symlink_to("../bin/busybox")
    if len(list((root / "lib/modules").glob("*/extra/flip-cpu-clock.ko"))) != 1:
        raise ValueError("the V90 clock control module is missing")
    if len(list((root / "lib/modules").glob("*/kernel/drivers/video/fbdev/st7789sfb.ko"))) != 1:
        raise ValueError("the panel module was not extracted")
    if len(list((root / "lib/modules").glob("*/kernel/drivers/usb/gadget/legacy/g_serial.ko"))) != 1:
        raise ValueError("the USB serial module was not extracted")

    set_runtime_permissions(root)
    if overrides or candidate:
        write_manifest(tools / "binaries", root, boot, gap,
                       len(selected_cores(parity, candidate, archive.is_file())))
    data = work / "root.squashfs"
    system_size = system_mib * 1024 * 1024
    run("mksquashfs", root, data, "-comp", "lz4", "-b", "65536",
        "-all-root", "-noappend", "-no-progress")
    if data.stat().st_size > system_size:
        raise ValueError(f"SquashFS exceeds the {system_mib} MiB SYSTEM partition")
    run("unsquashfs", "-s", data)
    with data.open("r+b") as stream:
        stream.truncate(system_size)

    write_disk(out, mbr, gap, boot, data, system_size, work)
    print(f"{out.name}: {out.stat().st_size} bytes")


def write_disk(out, mbr, gap, boot, system, system_size, work):
    # Reserve P3 in the MBR, but normally let confirmed setup write its header.
    compact = os.environ.get("FLIP_COMPACT", "1") == "1"
    sectors = system_size // SECTOR
    swap_start = ROOT_LBA + sectors
    new_mbr = bytearray(mbr)
    new_mbr[440:444] = b"FLPC" if compact else b"FLPA"
    new_mbr[446:510] = (entry(BOOT_LBA, BOOT_SECTORS, 0x0B, True)
                       + entry(ROOT_LBA, sectors, 0x83)
                       + entry(swap_start, SWAP_SECTORS, 0x82) + bytes(16))
    swap = work / "swap.img"
    if not compact:
        with swap.open("xb") as stream:
            stream.truncate(SWAP_SECTORS * SECTOR)
        swap.chmod(0o600)
        run("mkswap", "--pagesize", str(SWAP_PAGE), "--label", "SWAP",
            "--uuid", "clear", swap)
    with out.open("xb") as disk, boot.open("rb") as p1, system.open("rb") as p2:
        disk.write(new_mbr)
        disk.write(gap)
        shutil.copyfileobj(p1, disk)
        shutil.copyfileobj(p2, disk)
        if not compact:
            with swap.open("rb") as p3:
                copy_bytes(p3, disk, SWAP_PAGE)
            # Clear stale DATA headers on reused cards without creating P4.
            disk.truncate((swap_start + SWAP_SECTORS) * SECTOR + DATA_HEADER_BYTES)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("miyoo_zip", type=Path)
    parser.add_argument("busybox_deb", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("menu", type=Path)
    parser.add_argument("storage", type=Path)
    parser.add_argument("launcher", type=Path)
    parser.add_argument("music_source", type=Path)
    parser.add_argument("alsa_headers", type=Path)
    parser.add_argument("zig", type=Path)
    parser.add_argument("kernel", type=Path)
    parser.add_argument("tools", type=Path)
    args = parser.parse_args()
    if args.output.exists() or args.output.is_symlink() or args.output.suffix != ".img":
        parser.error("output must be a new .img file")
    check_hash(args.miyoo_zip, RELEASE_SHA)
    check_hash(args.busybox_deb, BUSYBOX_DEB_SHA)
    with tempfile.TemporaryDirectory(prefix="flip-", dir=args.output.parent) as tmp:
        # Keep the temporary contents accessible only to the builder.
        Path(tmp).chmod(0o700)
        build(args.miyoo_zip, args.busybox_deb, args.output, args.menu, args.storage,
              args.launcher, args.music_source, args.alsa_headers, args.zig, args.kernel.resolve(),
              args.tools.resolve(), Path(tmp).resolve())


if __name__ == "__main__":
    main()
