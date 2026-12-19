"""Probe the image's BusyBox shell on a disposable copy of compact.py's third card."""
import hashlib
import os
from pathlib import Path
import pty
import select
import subprocess as sp
import sys
import time
import tty

import boot

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "scripts"))
import v90_check as check

card, kernel = sys.argv[1:]
args = [card, "--kernel", kernel,
        "--display", "none", "--size-mib", "512", "--shell"]
if os.environ.get("QEMU_DATA"):
    args += ["--qemu-data", os.environ["QEMU_DATA"]]


def wait_prompt(master):
    log = b""
    deadline = time.monotonic() + 40
    while b"# " not in log:
        if not select.select([master], [], [], max(0, deadline - time.monotonic()))[0]:
            raise TimeoutError(log[-512:])
        log = (log + os.read(master, 4096))[-4096:]


def probe(cmd):
    master, slave = pty.openpty()
    tty.setraw(slave)
    with sp.Popen(cmd, stdin=slave, stdout=slave) as vm:
        try:
            # --shell deliberately bypasses init. Normal boot is tested in compact.py.
            wait_prompt(master)
            os.write(master, b"mount -t proc proc /proc; "
                             b"mount -t sysfs sys /sys; mount -t tmpfs tmpfs /run; "
                             b"mkdir /run/flip-data; mount -t vfat /dev/mmcblk0p4 /run/flip-data; "
                             b"cat /run/flip-data/1 > /run/flip-data/sample.bin\n")
            wait_prompt(master)
            digest = hashlib.sha256(b"123\n").hexdigest()
            assert check.failures(check.snapshot(master, digest), digest) == ["swap"]
            os.write(master, b"busybox swapon /dev/mmcblk0p3\n")
            wait_prompt(master)
            report = check.snapshot(master, digest)
            assert not check.failures(report, digest), report
            print("PASS: virtual UART, missing then active P3, DATA checksum and kernel log")
        finally:
            vm.terminate()
            os.close(master)
            os.close(slave)


boot.main(args, run=probe)
