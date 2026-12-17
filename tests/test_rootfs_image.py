"""Check the actual SYSTEM inode records, independent of the builder's uid."""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from build import copy_bytes

with tempfile.TemporaryDirectory() as work:
    partition = Path(work) / "root.btrfs"
    with Path(sys.argv[1]).open("rb") as image, partition.open("wb") as out:
        # Start and length in sectors from the second MBR partition entry.
        mbr = image.read(512)
        boot = struct.unpack_from("<I", mbr, 446 + 8)[0]
        image.seek(boot * 512 + 43)
        assert image.read(11) == b"BOOT       "
        start, length = struct.unpack_from("<II", mbr, 446 + 16 + 8)
        image.seek(start * 512)
        copy_bytes(image, out, length * 512)
    info = subprocess.check_output(["btrfs", "inspect-internal", "dump-super", partition], text=True)
    assert re.search(r"^label\s+SYSTEM$", info, re.M), info[:512]
    print("PASS: FAT BOOT and Btrfs SYSTEM")
    dump = subprocess.check_output(
        ["btrfs", "inspect-internal", "dump-tree", "-t", "5", partition], text=True
    )

# Read metadata directly. Restoring to a host directory can substitute its owner.
modes = {}
for inode, mode, uid, gid in re.findall(
    r"key \((\d+) INODE_ITEM 0\) itemoff .*\n.*\n.* mode (\d+) links \d+ uid (\d+) gid (\d+)", dump
):
    assert uid == gid == "0", f"SYSTEM inode {inode} owned by {uid}:{gid}"
    modes[inode] = int(mode, 8)
assert modes and len(modes) == dump.count("INODE_ITEM 0) itemoff")
children = {(parent, name): inode for inode, parent, name in re.findall(
    r"key \((\d+) INODE_REF (\d+)\).*\n.* name: (.+)", dump
)}

for path, expected in (("/", 0o40755), ("/root", 0o40700), ("/bin/flip-music", 0o100755),
                       ("/bin/flip-helper", 0o100755), ("/bin/st-sdl", 0o100755), ("/bin/flip-explorer", 0o100755),
                       ("/etc/flip-explorer", 0o100755), ("/etc/flip-game", 0o100755),
                       ("/bin/retroarch", 0o100755), ("/etc/retroarch.cfg", 0o100644),
                       ("/usr/lib/libretro/gearboy_libretro.so", 0o100644),
                       ("/usr/share/alsa/alsa.conf", 0o100644)):
    inode = "256"  # Btrfs root directory
    for name in Path(path).parts[1:]:
        assert modes[inode] & 0o001, f"UID 1001 cannot traverse parent of {name}"
        inode = children[inode, name]
    assert modes[inode] == expected, (path, oct(modes[inode]))
    print(f"PASS: {path} 0:0 {expected & 0o7777:04o}")
print(f"PASS: all {len(modes)} SYSTEM inodes owned by 0:0")
