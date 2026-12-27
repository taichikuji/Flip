"""Run Boot to Game on disposable copies of compact.py's third card."""
import os
from pathlib import Path
import select
import socket
import subprocess as sp
import sys
import time

import boot

tests = Path(__file__).resolve().parents[1]
card, kernel, mode = sys.argv[1:]
expected = {
    "normal": "Probe.gb 0", "long": "Probe.gb 0",
    "stall": "DID NOT PRESENT VIDEO", "no-display": "DID NOT OPEN DISPLAY",
    "no-audio": "MISSING DEVICE /dev/snd/controlC0", "missing": "AUTOSTART: ROM:",
    "bypass": "--boot", "damaged": "Check DATA/RetroArch/retroarch.cfg.",
}
if mode not in expected:
    raise SystemExit(f"choose one of {list(expected)}")
args = [card, "--kernel", kernel, "--display", "none", "--size-mib", "512", "--shell"]
if os.environ.get("QEMU_DATA"):
    args += ["--qemu-data", os.environ["QEMU_DATA"]]


def probe(cmd):
    disk = Path(cmd[cmd.index("-drive") + 1].split("file=")[1])
    rom = disk.with_name("Probe.gb")
    sp.run([sys.executable, tests / "gb_probe.py", rom], check=True)
    sp.run(["mcopy", "-i", f"{disk}@@{393 << 20}", rom, "::/ROMs/"], check=True)
    lab = disk.with_name("lab.sh")
    lab.write_text("mode=" + mode + "\n" + Path(__file__).with_name("autostart.sh").read_text())
    sp.run(["mcopy", "-i", f"{disk}@@{393 << 20}", lab, "::/"], check=True)
    monitor = str(disk.with_name("monitor"))
    cmd[cmd.index("-monitor") + 1] = "unix:" + monitor + ",server,nowait"
    with sp.Popen(cmd, stdin=sp.PIPE, stdout=sp.PIPE) as vm:
        log = b""
        deadline = time.monotonic() + 120
        sent = held = False
        try:
            while b"LAB END" not in log:
                if not select.select([vm.stdout], [], [], max(0, deadline - time.monotonic()))[0]:
                    raise TimeoutError(log[-800:])
                chunk = os.read(vm.stdout.fileno(), 4096)
                assert chunk
                log += chunk
                if not sent and b"# " in log:
                    vm.stdin.write(b"/etc/flip-init; /etc/flip-swap; /etc/flip-data; "
                                   b"sh /run/flip-data/lab.sh\n")
                    vm.stdin.flush()
                    sent = True
                if mode == "bypass" and not held and b"LAB hold" in log:
                    with socket.socket(socket.AF_UNIX) as control:
                        control.connect(monitor)
                        control.sendall(b"sendkey ctrl 3000\n")
                        time.sleep(0.1)
                    held = True
                if b"LAB END" not in log and log.count(b"\n~ # ") > 1:
                    raise RuntimeError(log[-800:])
        finally:
            vm.terminate()
            print(log.decode(errors="replace").split("Adding 262140k")[-1][-2400:])
        assert b"LAB unlocked" in log and b"LAB cmd /bin/flip-launcher" in log
        assert expected[mode].encode() in log and b"FAILED" not in log
        if mode in ("normal", "long"):
            assert b"Content ran for" in log and b"Saved successfully" in log
            assert b"state.auto" in log and b"pswpout 0" in log
            if mode == "long":
                marks = {row.split()[1]: float(row.split()[2]) for row in log.splitlines()
                         if row.startswith((b"LAB start ", b"LAB finish "))}
                assert marks[b"finish"] - marks[b"start"] > 12
        else:
            assert b"--resume-game" not in log
        if mode in ("stall", "no-display", "normal", "long"):
            assert b"LAB repaired" in log
        if mode == "bypass":
            assert held and b"AUTOSTART:" not in log and b"LAB repaired" not in log


boot.main(args, run=probe)
