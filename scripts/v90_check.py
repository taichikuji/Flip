#!/usr/bin/env python3
"""Read a V90 Serial Console snapshot. Never send host arguments to its root shell."""
import argparse
import os
import re
import select
import sys
import termios
import time
import tty

# BusyBox ash echoes input. Split both markers so echo cannot pass as a reply.
PROBE = [
    r"printf '\nV90-%s\n' BEGIN",
    "busybox grep -E ' / | /run/flip-data ' /proc/mounts",
    "cat /proc/cmdline /proc/swaps",
    "busybox grep -E 'MemAvailable|SwapFree' /proc/meminfo",
    "busybox grep '^pswp' /proc/vmstat",
    "echo Hz=$(cat /sys/kernel/flip_cpu_clock/rate 2>/dev/null) uV=$(cat /sys/class/power_supply/miyoo-battery/voltage_now 2>/dev/null)",
    """busybox awk '/^Name:/{show=($2=="retroarch"||$2=="flip-music")} show&&/^(Name|VmHWM|VmRSS):/' /proc/[0-9]*/status""",
    "busybox dmesg | busybox awk 'tolower($0) ~ "
    r"/out of memory|oom-kill|killed process|i\/o error|fat-fs .*error/{print; bad=1} "
    'END{if(NR&&!bad)print "log-clean"}\'',
]


def snapshot(fd, digest, timeout=15):
    commands = PROBE.copy()
    if digest:
        commands.append("busybox sha256sum /run/flip-data/sample.bin")
    commands.append(r"printf '\nV90-%s\n' END")
    request = ("; ".join(commands) + "\n").encode()
    if os.write(fd, request) != len(request):
        raise OSError("incomplete serial write")
    deadline = time.monotonic() + timeout
    reply = b""
    while len(reply) < 65536:
        if not select.select([fd], [], [], max(0, deadline - time.monotonic()))[0]:
            raise TimeoutError("no complete reply from Serial Console")
        chunk = os.read(fd, 4096)
        if not chunk:
            raise OSError("console disconnected")
        reply += chunk.replace(b"\r", b"")
        match = re.search(rb"\nV90-BEGIN\n(.*?)\nV90-END\n", reply, re.S)
        if match:
            return match[1].decode(errors="replace")
    raise OSError("oversize reply")


def failures(report, digest):
    checks = {
        "SYSTEM": r"(?m)^(?:/dev/root|/dev/mmcblk0p2) / squashfs ro[, ]",
        "P2": r"(?m)(?:^| )root=/dev/mmcblk0p2(?: |$)",
        "DATA": r"(?m)^/dev/mmcblk0p4 /run/flip-data vfat rw[, ]",
        "swap": r"(?m)^/dev/mmcblk0p3\s+partition\s+262140\s",
        "kernel log": r"(?m)^log-clean$",
        "RAM": r"(?m)^MemAvailable:\s+\d+ kB",
        "swap I/O": r"(?m)^pswpin \d+\npswpout \d+",
    }
    if digest:
        checks["sample.bin"] = rf"(?m)^{digest}  /run/flip-data/sample\.bin$"
    missing = [key for key, pattern in checks.items() if not re.search(pattern, report)]
    return missing


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--sha256", help="expected SHA-256 of DATA/sample.bin")
    parser.add_argument("--samples", type=int, default=1, help="snapshots five seconds apart")
    args = parser.parse_args()
    if args.samples < 1 or (args.sha256 is not None and not re.fullmatch("[a-f0-9]{64}", args.sha256)):
        parser.error("use positive samples and a lowercase SHA-256")
    fd = os.open(args.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        saved = termios.tcgetattr(fd)
        try:
            tty.setraw(fd)
            cfg = termios.tcgetattr(fd)
            cfg[4] = cfg[5] = termios.B115200
            termios.tcsetattr(fd, termios.TCSANOW, cfg)
            for i in range(args.samples):
                if i:
                    time.sleep(5)
                # Hash once to avoid generating artificial SD traffic during play.
                digest = args.sha256 if i == 0 else None
                report = snapshot(fd, digest)
                print(time.strftime("%FT%T%z"), report, sep="\n", flush=True)
                bad = failures(report, digest)
                if bad:
                    sys.exit("FAIL: " + ", ".join(bad))
        finally:
            termios.tcsetattr(fd, termios.TCSANOW, saved)
    finally:
        os.close(fd)


if __name__ == "__main__":
    try:
        main()
    except (OSError, termios.error) as error:
        sys.exit(f"Serial Console: {error}")
