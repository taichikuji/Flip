#!/usr/bin/env python3
"""Boot a 32 MiB ARM926 guest and measure unmodified Flip RetroArch binaries."""
import argparse
import csv
from contextlib import ExitStack
import hashlib
import json
import lzma
import math
import os
from pathlib import Path
import re
import selectors
import shutil
import statistics
import struct
import subprocess as sp
import sys
import tempfile
import time
import zipfile


HERE = Path(__file__).resolve().parent


def system_partition(image, output):
    with ExitStack() as stack:
        if image.suffix == ".zip":
            archive = stack.enter_context(zipfile.ZipFile(image))
            entries = [p for p in archive.infolist() if p.filename.endswith(".img")]
            if len(entries) != 1:
                raise ValueError("use a Flip ZIP containing exactly one disk .img")
            disk = stack.enter_context(archive.open(entries[0]))
        elif image.suffix == ".xz":
            disk = stack.enter_context(lzma.open(image, "rb"))
        elif image.suffix == ".img":
            disk = stack.enter_context(image.open("rb"))
        else:
            raise ValueError("use a Flip .img, .img.xz, or .zip")
        mbr = disk.read(512)
        if len(mbr) != 512 or mbr[-2:] != b"\x55\xaa":
            raise ValueError("invalid MBR")
        start, blocks = struct.unpack_from("<II", mbr, 446 + 16 + 8)
        if start != 18432 or blocks not in (128 * 2048, 320 * 2048):
            raise ValueError("unexpected Flip SYSTEM geometry")
        disk.seek(start * 512)
        if disk.read(4) != b"hsqs":
            raise ValueError("SYSTEM must be SquashFS (dev23 or later)")
        target = stack.enter_context(output.open("wb"))
        target.write(b"hsqs")
        remaining = blocks * 512 - 4
        while remaining:
            data = disk.read(min(remaining, 1024 * 1024))
            if not data:
                raise ValueError("truncated SYSTEM partition")
            target.write(data)
            remaining -= len(data)


def boot(command, console, timeout):
    started = False
    start, stop = None, None
    with console.open("wb") as log, sp.Popen(command, stdin=sp.PIPE, stdout=sp.PIPE,
                                            stderr=sp.STDOUT, bufsize=0) as vm:
        watch = selectors.DefaultSelector()
        watch.register(vm.stdout, selectors.EVENT_READ)
        try:
            end = time.monotonic() + timeout
            tail = b""
            while time.monotonic() < end and watch.select(max(0, end - time.monotonic())):
                data = os.read(vm.stdout.fileno(), 65536)
                now = time.monotonic()
                if not data:
                    break
                log.write(data)
                tail = (tail + data)[-131072:]
                if not started and re.search(rb"(?:^|\n)(?:/ ?# |~ # |# )", tail):
                    vm.stdin.write(b"/bin/mount -t proc proc /proc && /bin/mount -t vfat /dev/vdb /mnt && sh /mnt/guest.sh\n")
                    started = True
                if start is None and b"FLIPVM_GAME_START guest_s=" in tail:
                    start = now
                if stop is None and b"FLIPVM_GAME_END status=" in tail:
                    stop = now
                if b"Kernel panic - not syncing" in tail:
                    break
                if b"\nFLIPVM_DONE" in tail:
                    if start is not None and stop is not None:
                        return stop - start
                    break
            raise RuntimeError(f"VM did not finish; see {console}")
        finally:
            watch.close()
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(timeout=5)
                except sp.TimeoutExpired:
                    vm.kill()
                    vm.wait()


def metrics(report, wall, frames_requested):
    serial = (report / "serial.log").read_text(errors="replace")
    state = re.search(r"FLIPVM_GAME_END status=(\d+) guest_s=([\d.]+)", serial)
    start = re.search(r"FLIPVM_GAME_START guest_s=([\d.]+)", serial)
    if not state or not start:
        raise ValueError("missing VM markers")
    duration = float(state[2]) - float(start[1])
    log = (report / "retroarch.log").read_text(errors="replace")
    memory = (report / "memory.log").read_text(errors="replace")
    frames_file = report / "frames.csv"
    frame_ts = []
    if frames_file.exists():
        with frames_file.open() as f:
            # SIGKILL can leave the last buffered CSV row incomplete.
            frame_ts = [int(x["guest_monotonic_ns"]) for x in csv.DictReader(
                line for line in f if line.endswith("\n"))
                if (x.get("guest_monotonic_ns") or "").isdigit()]
    intervals = [(b-a)/1e6 for a, b in zip(frame_ts, frame_ts[1:]) if b > a]
    trace_valid = bool(intervals) and len(intervals) == len(frame_ts) - 1
    def percentile(fraction):
        return sorted(intervals)[math.ceil(len(intervals) * fraction) - 1] if intervals else None
    def mem(label, func):
        numbers = re.findall(rf"\b{label}\s*=\s*(\d+)", memory)
        return func(map(int, numbers)) if numbers else None
    def baseline(name):
        match = re.search(rf"^{name}:\s+(\d+) kB", serial, re.M)
        return int(match[1]) if match else None
    def counter(name):
        values = re.findall(rf"^{name} (\d+)", serial, re.M)
        return int(values[-1]) - int(values[0]) if len(values) >= 2 else None
    sound = report / "sound.raw"
    data = sound.read_bytes() if sound.exists() else b""
    pcm_format = re.search(r"Using (\S+) sample format for PLAYBACK", log)
    period = re.search(r"Period: \d+ periods per buffer \((\d+) frames, (\d+) bytes\)", log)
    block_align = int(period[2]) // int(period[1]) if period and int(period[1]) else None
    return dict(exit_status=int(state[1]), requested_frames=frames_requested, sdl_presentations=len(frame_ts),
                sdl_trace_valid=trace_valid, mem_total_kib=baseline("MemTotal"), idle_mem_available_kib=baseline("MemAvailable"),
                idle_slab_kib=baseline("Slab"),
                guest_run_seconds=round(duration, 3), host_run_seconds=round(wall, 3),
                presentations_per_guest_second=round(1000/statistics.mean(intervals), 2)
                    if trace_valid else None,
                presentation_p50_ms=percentile(.5) if trace_valid else None,
                presentation_p95_ms=percentile(.95) if trace_valid else None,
                presentation_p99_ms=percentile(.99) if trace_valid else None,
                presentation_max_ms=max(intervals) if trace_valid else None,
                min_mem_available_kib=mem("MemAvailable", min),
                peak_process_rss_kib=mem("VmHWM:", max), peak_anon_kib=mem("RssAnon:", max),
                peak_process_pss_kib=mem("Pss:", max), sampled_cpu_ticks=mem("CpuTicks", max),
                swap_in_pages=counter("pswpin"), swap_out_pages=counter("pswpout"),
                oom_kill=bool(re.search(r"Out of memory: Killed process", serial)),
                pcm_bytes=len(data) if sound.exists() else None,
                pcm_nonzero_bytes=sum(b != 0 for b in data) if sound.exists() else None,
                pcm_frames=len(data) // block_align if block_align and sound.exists() else None,
                pcm_format=pcm_format[1] if pcm_format else None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kernel", required=True, type=Path, help="directory with zImage and versatile-pb.dtb")
    parser.add_argument("--image", required=True, type=Path, help="Flip dev23+ .img, .img.xz, or .zip")
    parser.add_argument("--trace", required=True, type=Path, help="ARMv5 SDL interposer compiled from trace.c")
    parser.add_argument("--game-dir", required=True, type=Path)
    parser.add_argument("--rom", required=True, type=Path)
    parser.add_argument("--core", required=True, choices=["gpsp", "pcsx_rearmed"])
    parser.add_argument("--core-override", type=Path, help="optional matched ARM variant of the selected core")
    parser.add_argument("--frames", type=int, default=600)
    parser.add_argument("--bios-dir", type=Path)
    parser.add_argument("--keys", type=Path, help="start-frame end-frame SDL-keycode, one range per line")
    parser.add_argument("--audio", action="store_true",
                        help="capture PCM to the FAT payload; omit for timing and memory runs")
    parser.add_argument("--no-auto-state", action="store_true", help="test without serializing an automatic state on exit")
    parser.add_argument("--swap-mib", choices=[0, 32, 64, 128, 256], type=int, default=256,
                        help="swap on a new disposable VM disk (default: 256 MiB, like Flip)")
    parser.add_argument("--qemu", default="qemu-system-arm")
    parser.add_argument("--qemu-data", type=Path, help="optional QEMU device data directory")
    parser.add_argument("--timeout", type=int, default=150)
    parser.add_argument("--report", required=True, type=Path)
    a = parser.parse_args()
    if not 60 <= a.frames <= 3600 or a.timeout < 15:
        parser.error("frames must be 60–3600 and timeout >=15 s")
    if a.rom.is_absolute() or ".." in a.rom.parts or "\n" in str(a.rom):
        parser.error("--rom must be a relative file inside --game-dir")
    game = a.game_dir / a.rom
    if not game.is_file():
        parser.error(f"not a file: {game}")
    for directory in [a.game_dir, a.bios_dir]:
        if directory and any(p.is_symlink() or not (p.is_file() or p.is_dir()) for p in directory.rglob("*")):
            parser.error("fixture directories must contain only regular files and directories")
    mformat = shutil.which("mformat")
    mcopy = shutil.which("mcopy")
    if not mformat or not mcopy:
        parser.error("install mtools or put mformat and mcopy on PATH")
    report = a.report.resolve()
    report.mkdir()
    with tempfile.TemporaryDirectory(prefix="flip-vm-") as temp:
        t = Path(temp)
        tree = t / "tree"
        tree.mkdir()
        shutil.copytree(a.game_dir, tree / "games")
        if a.bios_dir:
            shutil.copytree(a.bios_dir, tree / "bios")
        else:
            (tree / "bios").mkdir()
        shutil.copyfile(a.trace, tree / "trace.so")
        shutil.copyfile(HERE / "guest.sh", tree / "guest.sh")
        if a.keys:
            shutil.copyfile(a.keys, tree / "keys.txt")
        if a.core_override:
            shutil.copyfile(a.core_override, tree / "override.so")
        for key, value in dict(core=a.core, rom=a.rom, frames=a.frames, audio=int(a.audio),
                               swap=int(a.swap_mib > 0), no_auto_state=int(a.no_auto_state)).items():
            (tree / key).write_text(f"{value}\n")
        system_partition(a.image, t / "system.img")
        payload = t / "data.img"
        size = sum(p.stat().st_size for p in tree.rglob("*") if p.is_file())
        sectors = (size + 96 * 1024 * 1024 + 511) // 512
        with payload.open("wb") as f:
            f.truncate(sectors * 512)
        sp.run([mformat, "-i", str(payload), "-T", str(sectors), "-F", "::"], check=True)
        sp.run([mcopy, "-s", "-i", str(payload), *(str(p) for p in tree.iterdir()), "::/"], check=True)
        cmd = [a.qemu, "-M", "versatilepb", "-cpu", "arm926", "-m", "32M",
               "-display", "none", "-serial", "stdio", "-monitor", "none", "-nic", "none",
               "-no-reboot", "-audiodev", "none,id=audio0", "-global", "pl041.audiodev=audio0",
               "-kernel", str(a.kernel / "zImage"), "-dtb", str(a.kernel / "versatile-pb.dtb"),
               "-append", "console=ttyAMA0 root=/dev/vda rootfstype=squashfs ro rootwait init=/bin/sh"]
        if a.qemu_data:
            cmd += ["-L", str(a.qemu_data)]
        def disk(path, read_only=False):
            index = cmd.count("-drive")
            cmd.extend(["-drive", f"file={path},format=raw,if=none,id=d{index},cache=writethrough"
                        + (",readonly=on" if read_only else ""),
                        "-device", f"virtio-blk-pci,drive=d{index},disable-modern=on"])
        disk(t / "system.img", True)
        disk(payload)
        if a.swap_mib:
            swap = t / "swap.img"
            with swap.open("wb") as f:
                f.truncate(a.swap_mib * 1024 * 1024)
            disk(swap)
        wall = None
        try:
            wall = boot(cmd, report / "serial.log", a.timeout)
        finally:
            for name in ("retroarch.log", "memory.log", "frames.csv", "dmesg.log", "sound.raw"):
                sp.run([mcopy, "-i", str(payload), "::/" + name, str(report / name)],
                       stdout=sp.DEVNULL, stderr=sp.DEVNULL)
        result = metrics(report, wall, a.frames)
        def sha(path):
            with path.open("rb") as f:
                return hashlib.file_digest(f, "sha256").hexdigest()
        result.update(core=a.core, rom=str(a.rom), rom_sha256=sha(game), image_sha256=sha(a.image),
                      fixture_sha256={str(p.relative_to(a.game_dir)): sha(p)
                                      for p in sorted(a.game_dir.rglob("*")) if p.is_file()},
                      bios_sha256={str(p.relative_to(a.bios_dir)): sha(p)
                                   for p in sorted(a.bios_dir.rglob("*")) if p.is_file()} if a.bios_dir else {},
                      keys_sha256=sha(a.keys) if a.keys else None, trace_sha256=sha(a.trace),
                      kernel_sha256=sha(a.kernel / "zImage"), swap_configured_mib=a.swap_mib,
                      audio_capture_enabled=a.audio, auto_state_at_exit=not a.no_auto_state,
                      qemu=sp.check_output([a.qemu, "--version"], text=True).splitlines()[0])
        if a.core_override:
            result["core_override_sha256"] = sha(a.core_override)
        output = json.dumps(result, indent=2) + "\n"
        (report / "report.json").write_text(output)
        print(output, end="")
        if not result["sdl_trace_valid"]:
            print("Invalid benchmark: expected at least two strictly increasing SDL presentation timestamps.",
                  file=sys.stderr)
        return 0 if result["exit_status"] == 0 and result["sdl_trace_valid"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
