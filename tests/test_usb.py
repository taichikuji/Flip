#!/usr/bin/env python3
"""Exercise Flip's USB switch script with fake sysfs, mounts and gadget processes."""
import os
from pathlib import Path
import subprocess
import tempfile

source = Path(__file__).resolve().parents[1].joinpath("rootfs", "etc/flip-usb").read_text()
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    for name in ("run", "dev", "sys/module", "bin", "etc", "usr/sbin"):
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
if [ "$2" = functionfs ]; then touch "${4}/ep0"; fi
''')
    executable("bin/umount", '''
echo "unmount" >> "$FAKE/trace"
rm -f "$1"/ep*
''')
    executable("bin/busybox", 'exec "$@"\n')
    executable("bin/getty", 'exec sleep 120\n')
    executable("usr/sbin/umtprd", '''
[ ! -e "$FAKE/run/fail-mtp" ] || exit 1
touch "$FAKE/dev/ffs-mtp/ep1"
exec sleep 120
''')
    executable("etc/flip-checkpoint", 'echo "$1" >> "$FAKE/trace"\n')

    for absolute in ("/run/", "/sys/", "/dev/", "/usr/sbin/umtprd", "/etc/flip-checkpoint"):
        source = source.replace(absolute, temp + absolute)
    script = root / "switch"
    script.write_text(source)
    env = os.environ | {"FAKE": temp, "PATH": f"{root / 'bin'}:/usr/bin:/bin"}

    def command(mode, rc=0):
        result = subprocess.run(["sh", script, mode], env=env, timeout=10)
        assert result.returncode == rc, (mode, result.returncode, rc)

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
        command("files")
        gadget("g_ffs")
        assert "disappear on reboot" in (root / "run/flip-transfer/FLIPTEST.TXT").read_text()
        command("serial")
        gadget("g_serial")
        command("off")
        gadget()
        (root / "run/fail-mtp").touch()
        command("files", 1)
        gadget()
        assert "requested=files result=1" in (root / "run/flip-usb.log").read_text()
        assert "requested=log result=0" in (root / "run/flip-usb.log").read_text()
        assert not (root / "run/flip-usb.pid").exists()
        print("PASS: serial ↔ MTP, diagnostics, off, and cleanup after failed MTP")
    finally:
        command("off")
