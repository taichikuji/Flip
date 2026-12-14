"""Keep dev11's bootloader and partition table; replace kernel, DT and modules."""
import hashlib
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
from build import boot_script, check_hash, copy_bytes  # noqa: E402

BASE_HASH = "b18d3d3c5eabf1bda827a7732f6bf6aecef61e9c4224ccdbd861832a177c0cda"
IMAGE = "Flip-v90-dev11-ex3.img"


def run(*args):
    subprocess.run(args, check=True)


def edit(path, old, new):
    contents = path.read_text()
    if contents.count(old) != 1:
        raise ValueError(f"{path.name}: original text mismatch")
    path.write_text(contents.replace(old, new))


def install(source, dest):
    shutil.copyfile(source, dest)
    dest.chmod(0o755)


def update_root(root, modules, audio):
    # No 5.15.141 kernel module is valid with the new kernel.
    shutil.rmtree(root / "lib/modules")
    shutil.copytree(modules, root / "lib/modules", symlinks=True)
    for name in ("flip-init", "flip-headless"):
        install(HERE / name, root / "etc" / name)
    install(audio, root / "bin/flip-audio-init")
    edit(root / "etc/flip-home", "# BusyBox respawns", """# No graphical UI or writes during headless bring-up.
[ ! -f /run/flip-hardware-probe ] || exec sleep 3600

# BusyBox respawns""")
    edit(root / "etc/flip-data", "\nreport() {", """
[ ! -f /run/flip-hardware-probe ] || exit 0

report() {""")
    edit(root / "etc/flip-usb",
         """    [ -w "$control" ] && printf '%s\\n' peripheral > "$control" || return 1""",
         """    # dev11-ex3 fixes the USB port in peripheral mode in the DT.
    for udc in /sys/class/udc/*; do [ ! -d "$udc" ] || break; done
    [ -d "$udc" ] || return 1""")
    edit(root / "etc/flip-usb",
         "control=/sys/devices/platform/soc/1c13000.usb/musb-hdrc.1.auto/mode",
         """# The diagnostic path may change across kernel versions.
control=
for candidate in /sys/bus/platform/devices/musb-hdrc.*/mode; do
    [ ! -r "$candidate" ] || { control=$candidate; break; }
done""")


def package(base, kernel, dtb, modules, audio, out):
    check_hash(base, BASE_HASH)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        tmp = Path(tmp)
        stage = tmp / IMAGE
        with ZipFile(base) as archive, archive.open("Flip-v90-dev11.img") as source, stage.open("wb") as target:
            shutil.copyfileobj(source, target)
        root_img, root = tmp / "new-root.btrfs", tmp / "root"
        root.mkdir()
        with stage.open("rb") as sd:
            mbr = sd.read(512)
            boot_start, boot_size = struct.unpack_from("<II", mbr, 454)
            root_start, root_size = struct.unpack_from("<II", mbr, 470)
            if (boot_start, boot_size, root_start) != (2048, 16384, 18432) or \
                mbr[440:444] != b"FLP8" or mbr[510:] != b"\x55\xaa" or \
                stage.stat().st_size != (root_start + root_size) * 512:
                raise ValueError("unexpected dev11 partition layout")
            sd.seek(root_start * 512)
            with root_img.open("wb") as part:
                copy_bytes(sd, part, root_size * 512)
        run("btrfs", "restore", "-m", "-S", root_img, root)
        update_root(root, modules, audio)
        root_img.unlink()
        with root_img.open("wb") as f:
            f.truncate(root_size * 512)
        run("mkfs.btrfs", "-q", "-K", "-O", "^block-group-tree", "--rootdir", root,
            "-L", "FLIPROOT", root_img)
        run("btrfs", "check", "--readonly", root_img)
        if root_img.stat().st_size != root_size * 512:
            raise ValueError("rebuilt root no longer fits the original geometry")
        with stage.open("r+b") as sd, root_img.open("rb") as src:
            sd.seek(root_start * 512)
            copy_bytes(src, sd, root_size * 512)

        if kernel.read_bytes()[0x24:0x28] != bytes.fromhex("18 28 6f 01") or \
            kernel.stat().st_size >= 0x80C00000 - 0x80008000:
            raise ValueError("invalid or oversized ARM zImage")
        if dtb.read_bytes()[:4] != bytes.fromhex("d0 0d fe ed") or dtb.stat().st_size >= 0x50000:
            raise ValueError("invalid or oversized DTB")
        boot = f"{stage}@@{boot_start * 512}"
        script = tmp / "boot.scr"
        script.write_bytes(boot_script((HERE / "boot.cmd").read_bytes()))
        for path, dest in ((kernel, "zImage"), (dtb, "flip-v90.dtb"), (script, "boot.scr")):
            run("mcopy", "-o", "-i", boot, path, "::" + dest)
            if subprocess.check_output(["mtype", "-i", boot, "::" + dest]) != path.read_bytes():
                raise ValueError(f"{dest}: boot readback differs")
        zip_path = tmp / (IMAGE[:-4] + ".zip")
        info = ZipInfo(IMAGE, (2025, 11, 30, 0, 0, 0))
        info.compress_type = ZIP_DEFLATED
        with ZipFile(zip_path, "w") as archive, stage.open("rb") as src, archive.open(info, "w") as zipped:
            shutil.copyfileobj(src, zipped)
        with ZipFile(zip_path) as archive:
            if archive.namelist() != [IMAGE] or archive.testzip() is not None:
                raise ValueError("invalid release ZIP")
        for path in (stage, zip_path):
            path.replace(out / path.name)
            with (out / path.name).open("rb") as f:
                print(hashlib.file_digest(f, "sha256").hexdigest(), path.name)


if __name__ == "__main__":
    package(*(Path(arg).resolve() for arg in sys.argv[1:]))
