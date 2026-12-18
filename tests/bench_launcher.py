#!/usr/bin/env python3
"""Measure the waiting launcher on Linux; the native app and devices are fixtures."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess as sp
import tempfile
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--source', type=Path, default=Path(__file__).resolve().parents[1])
p.add_argument('--report', type=Path, required=True)
p.add_argument('--idle-seconds', type=float, default=10.2)
a = p.parse_args()
source = a.source.resolve()
if a.report.exists() or a.idle_seconds < 1:
    p.error('use a new report file and an idle interval >=1 second')
fixture = Path(__file__).with_name('launcher_residency.c').resolve()
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w / 'flip-data').mkdir()
    (w / 'flip-data.mounted').touch()
    # Isolate index residency from the separate scanner. Catalog regression
    # tests cover real worker completion, rescan, and selection restoration.
    (w / 'flip-usb.lock').mkdir()
    (w / 'consoles').write_text('gb\tGame Boy\tgearboy\tgb\tauto\n')
    (w / 'systems').write_text('gearboy\tGearboy\tgb|gbc\n')
    sources = [source / f'src/{n}.c' for n in ('launcher', 'games', 'apps', 'app-profile', 'screen', 'theme', 'battery')]
    binary = w / 'launcher'
    flags = ['-D_GNU_SOURCE', '-Os', '-Wall', '-Wextra', '-Werror', '-I'+str(source / 'src'),
             f'-DFLIP_RUN="{w}"', f'-DFLIP_LIBRETRO="{w}"',
             f'-DFLIP_FACTORY_APPS="{source}/rootfs/etc/flip-profiles"', f'-DFLIP_USER_APPS="{w}/config"',
             '-Wl,'+','.join('--wrap='+n for n in ('screen_open', 'screen_close', 'screen_launcher', 'access', 'execl', 'poll'))]
    sp.run(['gcc', *flags, *sources, fixture, '-o', binary], check=True)
    results = {}
    for count in (0, 256, 4096):
        for depth in (0, 4):
            (w / 'flip-data/.flip-games-v1').write_text(''.join(
                'gb\t' + 'Folder1234567890/' * depth + f'Game{i:04d}.gb\n' for i in range(count)))
            runs = []
            for _ in range(7):
                start = time.monotonic()
                r = sp.run([binary], cwd=w, capture_output=True, timeout=10)
                assert r.returncode == 1, r
                # The fixture ends the event stream after returning from Apps.
                memory = {line.split(':')[0]: int(line.split()[1]) for line in
                          (w / 'memory').read_text().splitlines()[1:] if line.endswith(' kB')}
                status = {line.split(':')[0]: int(line.split()[1]) for line in
                          (w / 'status').read_text().splitlines() if line.endswith(' kB')}
                runs.append(dict(rss_kib=memory['Rss'], pss_kib=memory['Pss'],
                                 anonymous_pss_kib=memory['Pss_Anon'], rss_anon_kib=status['RssAnon'],
                                 high_water_kib=status['VmHWM'], fixture_ms=1000*(time.monotonic()-start)))
            results[f'{count}_paths_{depth}_folders'] = {
                'median': {key: statistics.median(row[key] for row in runs) for key in runs[0]}, 'runs': runs}
    try:
        sp.run([binary], cwd=w, env=os.environ | {'FLIP_BENCH_IDLE': '1'}, timeout=a.idle_seconds,
               stdout=sp.DEVNULL, stderr=sp.PIPE)
        raise AssertionError('idle launcher exited')
    except sp.TimeoutExpired:
        pass
    report = dict(platform='Linux host; device and native-app fixtures; not V90 app footprint',
                  source=str(source), sources_sha256={str(x.relative_to(source)): hashlib.sha256(x.read_bytes()).hexdigest()
                                                     for x in sources},
                  binary_bytes=binary.stat().st_size, residency=results,
                  idle_seconds=a.idle_seconds, idle_poll_timeouts_ms=(w / 'polls').read_text().splitlines())
    a.report.write_text(json.dumps(report, indent=2)+'\n')
    print(a.report)
