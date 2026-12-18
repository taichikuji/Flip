#!/usr/bin/env python3
"""Compare a waiting Home using the real renderer and identical cached catalogs.

Only framebuffer mapping and keypad hardware are simulated. RSS is Linux host
memory with an anonymous RGB565 framebuffer; it is not a V90 measurement.
"""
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
p.add_argument('--idle-seconds', type=float, default=10.5)
a = p.parse_args()
source = a.source.resolve()
assert a.idle_seconds >= 10.1 and not a.report.exists()
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w / 'flip-data').mkdir()
    (w / 'flip-data.mounted').touch()
    (w / 'flip-usb.lock').mkdir()  # isolate UI from the existing scanner
    (w / 'consoles').write_text('gb\tGame Boy\tgearboy\tgb\tauto\n')
    (w / 'systems').write_text('gearboy\tGearboy\tgb\n')
    fixture = w / 'screen-fixture.c'
    fixture.write_text(f'''
#define screen_open native_screen_open
#define screen_launcher native_screen_launcher
#define screen_files native_screen_files
#include "{source}/src/screen.c"
#undef screen_open
#undef screen_launcher
#undef screen_files
static unsigned frames;
bool screen_open(void) {{
    fix.line_length = 640; fix.smem_len = 640*240;
    var.bits_per_pixel = 16;
    var.red = (struct fb_bitfield){{11,5,0}};
    var.green = (struct fb_bitfield){{5,6,0}};
    var.blue = (struct fb_bitfield){{0,5,0}};
    fb = mmap(NULL, fix.smem_len, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    return fb != MAP_FAILED;
}}
bool screen_launcher(unsigned a, bool b, int c, bool d, bool e) {{
    ++frames; return native_screen_launcher(a,b,c,d,e);
}}
void screen_files(const struct file_view *v) {{ ++frames; native_screen_files(v); }}
#include "keypad.h"
#include <poll.h>
int keypad_open(void) {{ int pipefd[2]; return pipe2(pipefd, O_CLOEXEC) ? -1 : pipefd[0]; }}
int __real_poll(struct pollfd *, nfds_t, int);
int __wrap_poll(struct pollfd *p, nfds_t n, int ms) {{
    FILE *f = fopen("frames", "a");
    if (!f) return -1;
    fprintf(f, "%u %d\\n", frames, ms); fclose(f);
    return __real_poll(p,n,ms);
}}
''')
    binary = w / 'launcher'
    files = [source / f'src/{n}.c' for n in ('launcher', 'games', 'apps', 'app-profile', 'theme', 'battery')]
    sp.run(['gcc', '-D_GNU_SOURCE', '-Os', '-Wall', '-Wextra', '-Werror', '-I'+str(source/'src'),
            f'-DFLIP_RUN="{w}"', f'-DFLIP_LIBRETRO="{w}"', *files, fixture,
            '-Wl,--wrap=poll', '-o', binary], check=True)
    report = {'platform': __doc__, 'binary_bytes': binary.stat().st_size,
              'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
              'sources_sha256': {str(f.relative_to(source)): hashlib.sha256(f.read_bytes()).hexdigest()
                                 for f in [*files, source/'src/screen.c', source/'src/explorer.h',
                                           source/'src/games.h', *([source/'src/ui-font.h'] if (source/'src/ui-font.h').exists() else [])]},
              'catalogs': {}}
    for count in (0, 256, 4096):
        content = ''.join(f'gb\tFolder1234567890/Folder1234567890/Folder1234567890/Folder1234567890/Game{i:04d}.gb\n' for i in range(count))
        (w/'flip-data/.flip-games-v1').write_text(content)
        runs = []
        for trial in range(7):
            (w/'frames').unlink(missing_ok=True)
            with sp.Popen([binary], cwd=w, stdout=sp.DEVNULL, stderr=sp.PIPE) as run:
                deadline = time.monotonic() + 5
                while not (w/'frames').exists():
                    assert run.poll() is None and time.monotonic() < deadline
                    time.sleep(.005)
                memory = {line.split(':')[0]: int(line.split()[1]) for line in
                          Path(f'/proc/{run.pid}/smaps_rollup').read_text().splitlines()[1:] if line.endswith(' kB')}
                runs.append({k: memory[k] for k in ('Rss','Pss','Pss_Anon','Private_Dirty')})
                if count == 4096 and trial == 6:
                    ticks_before = sum(map(int, Path(f'/proc/{run.pid}/stat').read_text().split()[13:15]))
                    try:
                        run.wait(timeout=a.idle_seconds)
                        raise AssertionError('idle process exited')
                    except sp.TimeoutExpired:
                        pass
                    ticks_after = sum(map(int, Path(f'/proc/{run.pid}/stat').read_text().split()[13:15]))
                    frames = (w/'frames').read_text().splitlines()
                    assert len(frames) >= 2 and all(line.split()[0] == '1' for line in frames), frames
                    report['idle'] = {'seconds':a.idle_seconds, 'cpu_ticks':ticks_after-ticks_before,
                                      'ticks_per_second':os.sysconf('SC_CLK_TCK'), 'frame_counts_and_poll_ms':frames}
                run.terminate()
                run.wait(timeout=5)
        report['catalogs'][str(count)] = {'catalog_sha256':hashlib.sha256(content.encode()).hexdigest(), 'median_kib':{k:statistics.median(r[k] for r in runs) for k in runs[0]},'runs':runs}
    a.report.write_text(json.dumps(report,indent=2)+'\n')
    print(a.report)
