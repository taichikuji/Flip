#!/usr/bin/env python3
"""Exercise Flip's USB switch script with fake sysfs, mounts and gadget processes."""
import os
from pathlib import Path
import subprocess
import tempfile

etc = Path(__file__).resolve().parents[1] / "rootfs/etc"
source = (etc / "flip-usb").read_text()
config = (etc / "umtprd/umtprd.conf").read_text()
assert [line for line in config.splitlines() if line.startswith("storage ")] == [
    'storage "/run/flip-data" "DATA" "rw"'
]
assert "transfer:x:1003:1001:" in (etc / "passwd").read_text()
assert "data:x:1001:" in (etc / "group").read_text()
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    for name in ("run", "run/flip-data", "dev", "proc", "sys/module", "bin", "etc", "usr/sbin"):
        (root / name).mkdir(parents=True, exist_ok=True)
    mode = root / "sys/devices/platform/soc/1c13000.usb/musb-hdrc.1.auto/mode"
    mode.parent.mkdir(parents=True)
    mode.write_text("host\n")

    def executable(path, lines):
        p = root / path
        p.write_text("#!/bin/sh\nset -eu\n" + lines)
        p.chmod(0o755)

    executable("bin/modprobe", '''
if [ "$1" = -r ]; then
    echo "unload $2" >> "$FAKE/trace"
    /bin/rmdir "$FAKE/sys/module/$2"
    [ "$2" != g_serial ] || rm -f "$FAKE/dev/ttyGS0"
else
    echo "load $1" >> "$FAKE/trace"
    test ! -d "$FAKE/sys/module/g_ffs"
    test ! -d "$FAKE/sys/module/g_serial"
    /bin/mkdir "$FAKE/sys/module/$1"
    if [ "$1" = g_serial ]; then
        ln -s /dev/null "$FAKE/dev/ttyGS0"
    fi
fi
''')
    executable("bin/mount", '''
echo "mount $2" >> "$FAKE/trace"
if [ "$2" = functionfs ]; then
    [ "$4" = uid=1003,gid=1001,rmode=0500,fmode=0600 ]
    touch "${6}/ep0"
fi
''')
    executable("bin/umount", '''
echo "unmount" >> "$FAKE/trace"
rm -f "$1"/ep*
''')
    executable("bin/busybox", 'exec "$@"\n')
    executable("bin/start-stop-daemon", '''
[ "$1" = -S ] && [ "$2" = -c ] && [ "$3" = transfer:data ]
[ "$4" = -x ] && [ "$5" = /bin/setpriv ] && [ "$6" = -- ]
[ "$7" = --nnp ] && [ "$8" = "$FAKE/usr/sbin/umtprd" ]
shift 7
exec "$@"
''')
    executable("bin/sync", 'echo sync >> "$FAKE/trace"\n')
    executable("bin/getty", 'exec sleep 120\n')
    executable("usr/sbin/umtprd", '''
[ ! -e "$FAKE/run/fail-mtp" ] || exit 1
[ -f "$FAKE/run/flip-data/existing.txt" ]
echo transfer > "$FAKE/run/flip-data/from-pc.txt"
touch "$FAKE/dev/ffs-mtp/ep1"
exec sleep 120
''')
    executable("etc/flip-checkpoint", 'echo "$1" >> "$FAKE/trace"\n')

    for absolute in ("/run/", "/sys/", "/dev/", "/proc/", "/usr/sbin/umtprd", "/etc/flip-checkpoint"):
        source = source.replace(absolute, temp + absolute)
    script = root / "switch"
    script.write_text(source)
    env = os.environ | {"FAKE": temp, "PATH": f"{root / 'bin'}:/usr/bin:/bin"}

    def command(mode, rc=0):
        result = subprocess.run(["sh", script, mode], env=env, timeout=10)
        assert result.returncode == rc, (mode, result.returncode, rc)

    gate = root / "explorer"
    gate.write_text((etc / "flip-explorer").read_text().replace("/run/", temp + "/run/")
                    .replace("/bin/flip-explorer", temp + "/bin/flip-explorer"))
    executable("bin/flip-explorer", 'test -d "$FAKE/run/flip-usb.lock"\ntouch "$FAKE/entered"\n')

    def gadget(*names):
        assert {p.name for p in (root / "sys/module").iterdir()} == set(names)

    try:
        command("off")
        gadget()
        command("serial")
        gadget("g_serial")
        assert mode.read_text() == "peripheral\n"
        command("log")
        gadget("g_serial")
        data = root / "run/flip-data"
        mounts = root / "proc/mounts"
        marker = root / "run/flip-data.mounted"
        (data / "existing.txt").write_text("keep me")
        command("files", 1)
        gadget()
        marker.touch()
        for source, options in (("tmpfs", "rw"), (f"{temp}/dev/mmcblk0p3", "ro")):
            mounts.write_text(f"{source} {data} vfat {options},nosuid 0 0\n")
            command("files", 1)
            gadget()
        mounts.write_text(f"{temp}/dev/mmcblk0p3 {data} vfat rw,nosuid 0 0\n")
        command("files")
        gadget("g_ffs")
        blocked = subprocess.run(["sh", gate], env=env, capture_output=True, text=True)
        assert blocked.returncode == 1 and "USB Off" in blocked.stdout
        assert not (root / "entered").exists()
        assert (data / "existing.txt").read_text() == "keep me"
        assert not (root / "run/flip-transfer").exists()
        command("serial")
        gadget("g_serial")
        command("off")
        gadget()
        assert (data / "from-pc.txt").read_text() == "transfer\n"
        assert (root / "run/flip-games.rescan").is_file()
        subprocess.run(["sh", gate], env=env, check=True)
        assert (root / "entered").exists()
        lock = root / "run/flip-usb.lock"
        lock.mkdir()
        command("files", 1)
        gadget()
        lock.rmdir()
        assert "sync" in (root / "trace").read_text().splitlines()
        (root / "run/fail-mtp").touch()
        command("files", 1)
        gadget()
        assert "requested=files result=1" in (root / "run/flip-usb.log").read_text()
        assert "requested=log result=0" in (root / "run/flip-usb.log").read_text()
        assert not (root / "run/flip-usb.pid").exists()
        print("PASS: SD-backed MTP refuses missing or read-only data, switches modes, and flushes writes")
    finally:
        command("off")
