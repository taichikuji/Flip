"""Exercise the actual serial CLI over a PTY without touching a device."""
import os
from pathlib import Path
import pty
import select
import subprocess
import sys
import termios
import tty

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import v90_check as check

digest = "a" * 64
reply = f"""/dev/root / squashfs ro,relatime 0 0
/dev/mmcblk0p4 /run/flip-data vfat rw,nosuid,nodev,noexec 0 0
console=tty1 root=/dev/mmcblk0p2 ro
/dev/mmcblk0p3 partition 262140 0 -2
MemAvailable:  13988 kB
pswpin 0
pswpout 82
log-clean
{digest}  /run/flip-data/sample.bin"""

for old, new, error in [
    ("p3", "p5", "swap"), ("262140", "128", "swap"), ("vfat", "tmpfs", "DATA"),
    ("p2", "p1", "P2"), ("ro,", "rw,", "SYSTEM"), (digest, "b" * 64, "sample.bin"),
    ("pswpout", "missing", "swap I/O"), ("log-clean", "I/O error", "kernel log"),
]:
    assert error in check.failures(reply.replace(old, new), digest)

# Empty logs and known faults must fail closed even if dmesg exits successfully.
for message in ("", "I/O error", "Out of memory: Killed process", "normal boot"):
    command = check.PROBE[-1].split("| ", 1)[1].removeprefix("busybox ")
    log = subprocess.check_output(["sh", "-c", command], input=message, text=True)
    assert ("log-clean" in log) == (message == "normal boot")

master, slave = pty.openpty()
saved = termios.tcgetattr(slave)
with subprocess.Popen([sys.executable, check.__file__, os.ttyname(slave), "--sha256", digest],
                      stdout=subprocess.PIPE, stderr=subprocess.PIPE) as process:
    assert select.select([master], [], [], 5)[0]
    request = os.read(master, 4096)
    assert b"busybox sha256sum" in request and digest.encode() not in request
    assert b"V90-BEGIN" not in request and b"V90-END" not in request
    subprocess.run(["sh", "-n"], input=request, check=True)
    os.write(master, request + b"\r\nV90-BEGIN\r\n" + reply.encode() + b"\r\nV90-END\r\n")
    output, errors = process.communicate(timeout=5)
    assert process.returncode == 0 and reply.encode() in output, errors
assert termios.tcgetattr(slave) == saved
tty.setraw(slave)
try:
    check.snapshot(slave, None, 0.02)
except TimeoutError:
    pass
else:
    raise AssertionError("silent console accepted")
os.close(master)
os.close(slave)
print("Serial PTY, echo, timeout, storage, fault and checksum guards: OK")
