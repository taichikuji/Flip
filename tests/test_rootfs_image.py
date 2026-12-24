"""Check BOOT and the on-disk SYSTEM metadata without mounting the image."""
from pathlib import Path
import hashlib
import re
import stat
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from build import DATA_HEADER_BYTES, SCRIPTS, SWAP_PAGE, SWAP_SECTORS, boot_script, copy_bytes

with tempfile.TemporaryDirectory() as work:
    boot, partition, script = (Path(work) / name for name in
                               ("boot.fat", "root.squashfs", "boot.scr"))
    image_path = Path(sys.argv[1])
    with image_path.open("rb") as image:
        mbr = image.read(512)
        assert mbr[440:444] in (b"FLPA", b"FLPC") and mbr[510:] == b"\x55\xaa"
        compact = mbr[440:444] == b"FLPC"
        assert mbr[494:510] == bytes(16), "DATA must be absent before first boot"
        p1, p2 = mbr[446:462], mbr[462:478]
        assert (p1[0], p1[4], *struct.unpack_from("<II", p1, 8)) == (0x80, 0x0B, 2048, 16384)
        start, length = struct.unpack_from("<II", p2, 8)
        assert (p2[0], p2[4], start) == (0, 0x83, 18432)
        assert length in (128 * 2048, 320 * 2048)
        p3 = mbr[478:494]
        assert (p3[0], p3[4], *struct.unpack_from("<II", p3, 8)) == (0, 0x82, start + length, SWAP_SECTORS)
        if compact:
            assert image_path.stat().st_size == (start + length) * 512
        else:
            data_start = (start + length + SWAP_SECTORS) * 512
            assert image_path.stat().st_size == data_start + DATA_HEADER_BYTES
            image.seek(data_start)
            assert image.read(DATA_HEADER_BYTES) == bytes(DATA_HEADER_BYTES)
            image.seek((start + length) * 512)
            header = image.read(SWAP_PAGE)
            assert header[-10:] == b"SWAPSPACE2"
            assert struct.unpack_from("<III", header, 1024) == (1, 65535, 0)
            assert header[1052:1068].rstrip(b"\0") == b"FLIPSWAP"
        image.seek(2048 * 512 + 43)
        assert image.read(11) == b"BOOT       "
        image.seek(2048 * 512)
        with boot.open("wb") as out:
            copy_bytes(image, out, 16384 * 512)
        with partition.open("wb") as out:
            copy_bytes(image, out, length * 512)

    subprocess.run(["mcopy", "-i", boot, "::boot.scr", script], check=True)
    commands = (SCRIPTS / "boot.cmd").read_bytes()
    assert script.read_bytes() == boot_script(commands)
    assert re.search(rb'^run bootcmd_args\nsetenv bootargs "\$\{bootargs\} rootfstype=squashfs"\n',
                     commands, re.M)
    assert commands.index(b"rootfstype=squashfs") < commands.index(b"bootz")
    print(f"PASS: FAT BOOT, SquashFS bootargs and {length // 2048} MiB SYSTEM at LBA {start}")

    info = subprocess.check_output(["unsquashfs", "-s", partition], text=True)
    assert "Found a valid SQUASHFS 4:0 superblock" in info, info
    assert "Compression lz4\n" in info and "Block size 65536\n" in info, info
    listing = subprocess.check_output(["unsquashfs", "-lln", partition], text=True)
    print("PASS: SquashFS LZ4 with 64 KiB blocks")
    if "--bundle" in sys.argv[2:]:
        expected = {}
        for line in Path(sys.argv[3]).read_text().splitlines():
            digest, path = line.split("  ", 1)
            if path.startswith("SYSTEM/usr/lib/libretro/") and path.endswith("_libretro.so"):
                expected[path.removeprefix("SYSTEM/")] = digest
        selected = set((SCRIPTS / "bundle-cores.txt").read_text().split())
        assert set(expected) == {f"usr/lib/libretro/{key}_libretro.so" for key in selected}
        for path, digest in expected.items():
            data = subprocess.check_output(["unsquashfs", "-cat", partition, path])
            assert hashlib.sha256(data).hexdigest() == digest, f"packaged core mismatch: {path}"
        print(f"PASS: {len(expected)} packaged core hashes match the build manifest")

# Use the image metadata, not host ownership after unprivileged extraction.
modes = {}
for line in listing.splitlines():
    mode, owner, _, _, _, path = line.split(maxsplit=5)
    assert owner == "0/0", f"SYSTEM path {path} owned by {owner}"
    path = path.split(" -> ", 1)[0] if mode.startswith("l") else path
    assert path == "squashfs-root" or path.startswith("squashfs-root/")
    path = Path("/") / path.removeprefix("squashfs-root").lstrip("/")
    modes[path] = mode

inodes = re.search(r"^Number of inodes (\d+)$", info, re.M)
assert inodes and len(modes) == int(inodes[1]), "expected one entry for every SYSTEM inode"

for path, expected in (("/", 0o40755), ("/root", 0o40700), ("/bin/flip-music", 0o100755),
                       ("/bin/flip-helper", 0o100755), ("/bin/st-sdl", 0o100755),
                       ("/bin/flip-explorer", 0o100755), ("/etc/flip-explorer", 0o100755),
                       ("/etc/flip-game", 0o100755), ("/bin/retroarch", 0o100755),
                       ("/etc/retroarch.cfg", 0o100644),
                       ("/etc/retroarch-filters/gba-mix.filt", 0o100644),
                       ("/usr/lib/libretro/gearboy_libretro.so", 0o100644),
                       ("/usr/share/alsa/alsa.conf", 0o100644)):
    record = Path(path)
    for parent in record.parents:
        assert modes[parent][-1] == "x", f"UID 1001 cannot traverse {parent}"
    assert modes[record] == stat.filemode(expected), (path, modes[record])
    print(f"PASS: {path} 0:0 {expected & 0o7777:04o}")
print(f"PASS: all {len(modes)} SYSTEM inodes owned by 0:0")

if "--bundle" in sys.argv[2:]:
    expected_cores = set((SCRIPTS / "bundle-cores.txt").read_text().split())
    installed_cores = {p.name.removesuffix("_libretro.so") for p in modes
                       if p.parent == Path("/usr/lib/libretro") and p.name.endswith("_libretro.so")}
    infos = {p.name.removesuffix("_libretro.info") for p in modes
             if p.parent == Path("/usr/share/libretro") and p.name.endswith("_libretro.info")}
    assert installed_cores == infos == expected_cores, "bundle core files and metadata must match the selection"
    print(f"PASS: exact {len(expected_cores)}-core bundle inventory")
