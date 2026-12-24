#!/usr/bin/env python3
"""Replay source provenance and embedded-data checks without extracting ROMs."""
from contextlib import contextmanager
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile

from build import DEV_CORES, selected_cores

kit = Path(__file__).resolve().parents[1]
licenses = kit / "licenses"
# One positive control per core. Compare entire files/byte arrays, not short signatures.
embedded = {
    "81": "bin/ROM/zx81.rom",
    "cap32": "cap32/rom/464.h",
    "fuse": "fuse/roms/48.rom",
    "gpsp": "bios/open_gba_bios.bin",
    "theodore": "src/rom/basic-128_memo7.inc",
    "vecx": "bios/system.bin",
}


def rows(path):
    return [line.split("\t") for line in path.read_text().splitlines()]


def check(condition, message):
    if not condition:
        raise ValueError(message)


def verify(file, expected):
    digest = hashlib.file_digest(file, "sha256").hexdigest()
    check(digest == expected, f"SHA-256 mismatch: expected {expected}, got {digest}")
    file.seek(0)


@contextmanager
def archive(url, digest):
    with tempfile.TemporaryFile() as tmp:
        subprocess.run(["curl", "-fsSL", "--retry", "2", "--proto", "=https", url],
                       stdout=tmp, check=True)
        tmp.seek(0)
        verify(tmp, digest)
        with tarfile.open(fileobj=tmp, mode="r|gz") as source:
            yield source


def inspect(key, record, source, root):
    _, digest, url, evidence = source
    needed = {evidence}
    if root and key in embedded:
        needed.add(embedded[key])
    with archive(url, digest) as tar:
        for member in tar:
            path = member.name.partition("/")[2]
            if path not in needed:
                continue
            check(member.isfile() and 0 < member.size <= 2**22, member.name)
            needed.remove(path)
            if path == embedded.get(key):
                data = tar.extractfile(member).read()
                if path.endswith((".h", ".inc")):
                    data = bytes(int(x, 16) for x in re.findall(rb"0[xX]([0-9a-fA-F]{1,2})\b", data))
                elf = root / "usr/lib/libretro" / (key + "_libretro.so")
                with elf.open("rb") as file:
                    verify(file, record[3])
                    check(len(data) >= 8192 and data in file.read(), f"{key}: no complete match")
                print(key, path, len(data), hashlib.sha256(data).hexdigest())
            if not needed:
                break
    check(not needed, f"{key}: missing {needed}")
    print(key, "verified", evidence, flush=True)


def metadata(catalog):
    wanted = {row[4] + "_libretro.info": row[5] for row in catalog.values()}
    notice = licenses / "libretro-core-info-MIT.txt"
    wanted["COPYING"] = hashlib.sha256(notice.read_bytes()).hexdigest()
    with archive("https://codeload.github.com/libretro/libretro-core-info/tar.gz/refs/tags/v1.16.0.3",
                 "8f977dc30b862a143fa8bbb555232f00c6c2b7c74cdb8bcf2efb0302bca44c4c") as tar:
        for member in tar:
            name = member.name.partition("/")[2]
            if name in wanted:
                check(member.isfile(), name)
                check(hashlib.sha256(tar.extractfile(member).read()).hexdigest() == wanted.pop(name), name)
    check(not wanted, f"missing metadata {wanted}")


def public_core_preflight(root, catalog, report, bundle_manifest=None):
    """Compare installed core files with the pinned inventory."""
    target = root / "usr/lib/libretro"
    metadata = root / "usr/share/libretro/systems"
    check(target.is_dir() and metadata.is_file(), "not an extracted Flip SYSTEM")
    listed = [line.split("\t", 1)[0] for line in metadata.read_text().splitlines()]
    check(listed and len(listed) == len(set(listed)), "missing or duplicate core catalog entries")
    cores = {p.name.removesuffix("_libretro.so"): p for p in target.iterdir()
             if p.name.endswith("_libretro.so")}
    check(cores.keys() == set(listed), "core files do not match the installed catalog")
    expected = None
    if bundle_manifest:
        expected = {}
        for line in bundle_manifest.read_text().splitlines():
            digest, path = line.split("  ", 1)
            if path.startswith("SYSTEM/usr/lib/libretro/") and path.endswith("_libretro.so"):
                key = Path(path).name.removesuffix("_libretro.so")
                check(key not in expected and re.fullmatch("[0-9a-f]{64}", digest), "invalid core manifest")
                expected[key] = digest
        check(set(expected) == set(cores) == {row[0] for row in selected_cores(True, bundle=True)},
              "bundle core manifest or installed selection mismatch")
    blocked = []
    for key, path in sorted(cores.items()):
        check(path.is_file() and not path.is_symlink(), f"{key}: not a regular core file")
        with path.open("rb") as f:
            check(f.read(4) == b"\x7fELF", f"{key}: not an ELF core")
            f.seek(0)
            digest = hashlib.file_digest(f, "sha256").hexdigest()
        if key not in catalog or f"|`{key}`|" not in report:
            blocked.append(f"{key}: not in the pinned catalog")
            continue
        if expected is not None and digest != expected[key]:
            blocked.append(f"{key}: binary differs from the bundle manifest")
            continue
        # 2048 was built locally from pinned and patched sources. Its exact
        # artifact is recorded in the supplied build manifest, not Beta 2.
        if expected is not None and key == "2048":
            continue
        if digest != catalog[key][3] and digest != DEV_CORES.get(key, (None,))[0]:
            blocked.append(f"{key}: binary differs from the recorded build")
    for item in blocked:
        print(item)
    check(not blocked, f"core inventory mismatch ({len(blocked)} entries)")
    print("Core inventory matches the recorded pins.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fetch", action="store_true", help="verify pinned source archives and info")
    parser.add_argument("--root", type=Path, help="restored parity SYSTEM for embedded-data checks")
    parser.add_argument("--public-core-preflight", type=Path, help="compare the exact extracted SYSTEM with the pinned inventory")
    parser.add_argument("--bundle-manifest", type=Path, help="exact .binaries manifest for a rebuilt bundle")
    parser.add_argument("cores", nargs="*", help="optional subset for online checks")
    args = parser.parse_args()
    catalog = {row[0]: row for row in rows(kit / "scripts/beta2.tsv")}
    sources = rows(licenses / "beta2-sources.tsv")
    check(len(catalog) == len(sources) == 70, "unexpected catalog size")
    check(set(args.cores) <= catalog.keys(), "unknown core")
    report = (licenses / "Beta2.md").read_text()
    for source in sources:
        key, digest, url, evidence = source
        record = catalog[key]
        check(re.fullmatch("[0-9a-f]{64}", digest) and record[7] in url, key)
        check(report.count(f"|`{key}`|") == 1, f"missing or duplicate source reference: {key}")
        if (args.fetch or args.root) and (not args.cores or key in args.cores):
            inspect(key, record, source, args.root)
    check({s[0] for s in sources} == catalog.keys(), "core list mismatch")
    if args.fetch or args.root:
        metadata(catalog)
    if args.bundle_manifest and not args.public_core_preflight:
        parser.error("--bundle-manifest requires --public-core-preflight")
    if args.public_core_preflight:
        try:
            public_core_preflight(args.public_core_preflight, catalog, report, args.bundle_manifest)
        except ValueError as exc:
            parser.exit(1, f"{exc}\n")
    print("70 source pins and references checked.")


if __name__ == "__main__":
    main()
