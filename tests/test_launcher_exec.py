#!/usr/bin/env python3
"""Launcher exec/helper/return with simulated devices and a tiny game process.

No RetroArch substitute UI: the fixture only exits, fails or signals. The
separate stock RetroArch flow test still owns real core/menu/save verification.
Optionally run the production launcher on ARM926 via --arm ZIG QEMU.
"""
import argparse
import os
from pathlib import Path
import shlex
import subprocess as sp
import tempfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--arm', nargs=2, metavar=('ZIG', 'QEMU'))
a = p.parse_args()
repo = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    data = w / 'flip-data'
    (data / 'ROMs').mkdir(parents=True)
    (w / 'flip-app').mkdir()
    (w / 'flip-data.mounted').touch()
    name = 'Probe (1).gb'
    (data / 'ROMs' / name).write_bytes(b'game')
    (data / '.flip-games-v1').write_text(f'gb\t{name}\n')
    (data / '.flip-recent-v1').write_text(name + '\n')
    (w / 'systems').write_text('gearboy\tGearboy\tgb\n')
    (w / 'consoles').write_text('gb\tGame Boy\tgearboy\tgb\tauto\n')
    (w / 'cpu-clock').write_text('0\n')
    flags = ['-D_GNU_SOURCE', '-Os', '-Wall', '-Wextra', '-Werror', '-I'+str(repo / 'src'),
             f'-DFLIP_RUN="{w}"', f'-DFLIP_LIBRETRO="{w}"', f'-DFLIP_BIN="{w}"',
             f'-DFLIP_CPU_CLOCK_RATE="{w}/cpu-clock"']
    files = [repo / f'src/{n}.c' for n in ('launcher', 'games', 'apps', 'app-profile', 'screen', 'theme', 'battery')]
    fixture = repo / 'tests/games_flow.c'
    wraps = ('screen_open', 'screen_close', 'screen_files', 'ioctl')
    if a.arm:
        zig, qemu = map(lambda x: str(Path(x).resolve()), a.arm)
        cc = [zig, 'cc', '-target', 'arm-linux-musleabi', '-mcpu=arm926ej_s', '-static', '-Os']
        objects = []
        for source in [*files, fixture]:
            obj = w / (source.stem + '.o')
            aliases = [f'-D{f}=__wrap_{f}' for f in wraps] if source.stem in ('launcher', 'games') else []
            sp.run([*cc, *flags, *aliases, '-c', source, '-o', obj], check=True)
            objects.append(obj)
        sp.run([*cc, *objects, '-o', w / 'launcher.arm'], check=True)
        launcher = w / 'flip-launcher'
        launcher.write_text(f'#!/bin/sh\nexec {shlex.quote(qemu)} -cpu arm926 {shlex.quote(str(w / "launcher.arm"))} "$@"\n')
        launcher.chmod(0o755)
    else:
        sp.run(['gcc', *flags, *files, fixture, '-Wl,' + ','.join('--wrap='+f for f in wraps),
                '-o', w / 'flip-launcher'], check=True)
    device_wraps = ('getuid', 'getgid', 'setuid', 'setgid', 'setgroups', 'setrlimit',
                    'tcgetattr', 'tcsetattr', 'ioctl', 'mount', 'umount2', 'chmod', 'chown', 'open', 'stat', 'write')
    sp.run(['gcc', *flags, f'-DGAME_SCRIPT="{w}/game"',
            *(repo / f'src/{n}.c' for n in ('homebrew', 'ipk', 'app-profile')),
            repo / 'tests/games_helper_devices.c', '-lz',
            '-Wl,' + ','.join('--wrap='+f for f in device_wraps), '-o', w / 'flip-helper'], check=True)
    game = w / 'game'
    # The helper takes over exactly the launcher's PID. No Flip process waits
    # behind it while the game runs; /proc is inspected from the real child.
    game.write_text(f'''#!/bin/sh
set -eu
test -d '{w}/flip-usb.lock'
test "$(readlink /proc/$PPID/exe)" = '{w}/flip-helper'
printf '%s' "$PPID" > '{w}/game-parent'
echo "$1" >> '{w}/attempts'
case "$(cat '{w}/result')" in
  signal) kill -SEGV $$;;
  fail) exit 7;;
  display-fail) exec 8</dev/zero; sleep 0.4; exit 7;;
  display-signal) exec 8</dev/zero; sleep 0.4; kill -SEGV $$;;
  stall) exec 8</dev/zero; exec sleep 18;;
  no-display) exec sleep 18;;
  display) exec 8</dev/zero; : > "$FLIP_GAME_WORK/game-ready"; sleep 0.4;;
  *) exit 0;;
esac
''')
    game.chmod(0o755)
    for recent in (False, True):
        for result, notice in [('display', '-'), ('ok', 'RETROARCH DID NOT OPEN DISPLAY'),
                               ('fail', 'RETROARCH EXIT CODE 7'), ('signal', 'RETROARCH STOPPED: SIGNAL 11')]:
            (w / 'opens').unlink(missing_ok=True)
            (w / 'game-parent').unlink(missing_ok=True)
            (w / 'result').write_text(result)
            env = dict(os.environ, FIRST_KEYS='A', RETURN_KEYS='BXBL')
            if recent:
                env['FLIP_RECENT_VIEW'] = '1'
            else:
                env.pop('FLIP_RECENT_VIEW', None)
            run = sp.Popen([w / 'flip-launcher', '--resume-game', name, '0'], cwd=w,
                           env=env, text=True, stdout=sp.PIPE, stderr=sp.PIPE)
            stdout, stderr = run.communicate(timeout=20)
            assert run.returncode == 1, (stdout, stderr)
            folder = 'Recently Played' if recent else 'Game Boy'
            rows = [s for s in stdout.splitlines() if s.startswith(folder+': Probe')]
            assert rows == [f'{folder}: Probe (1) (-)', f'{folder}: Probe (1) ({notice})'], (stdout, stderr)
            assert (w / 'opens').read_text().splitlines() == [str(run.pid)] * 2
            assert (w / 'game-parent').read_text() == str(run.pid)
            assert not (w / 'flip-usb.lock').exists()
            assert (data / '.flip-recent-v1').read_text() == name+'\n'
            expected_home = 'Recently Played' if recent else 'Game Boy'
            assert f'home: {expected_home}\n' in stdout, stdout
            # X edits the console on Home. Recently Played has no shared profile.
            assert ('Game Boy: Core:' in stdout) == (not recent), stdout
            if not recent:
                assert stdout.count('home: Game Boy\n') == 2, stdout
            print(f'PASS: {"ARM926 launcher" if a.arm else "host"}: {folder}, {result}, same PID and selection, no resident launcher')

    journal = data / '.flip-recent-v1'
    toggle = data / '.flip-autostart'
    other = 'Second.gb'
    (data / 'ROMs' / other).write_bytes(b'game')
    (data / '.flip-games-v1').write_text(f'gb\t{name}\ngb\t{other}\n')

    def attempt(args, expected=None, result='display', **env):
        (w / 'opens').unlink(missing_ok=True)
        (w / 'flip-app/game-ready').unlink(missing_ok=True)
        (w / 'attempts').write_text('')
        (w / 'result').write_text(result)
        manual = '--resume-game' in args
        run = sp.run([w / 'flip-launcher', *args], cwd=w, timeout=15, text=True,
                     capture_output=True, env=dict(os.environ, FIRST_KEYS='A' if manual else '', RETURN_KEYS='B', **env))
        assert run.returncode == 1, run
        assert (w / 'attempts').read_text().splitlines() == ([expected] if expected else []), run
        if not manual:
            assert run.stdout.startswith('Game Boy:' if expected and result == 'display' else 'home:'), run
        assert not (w / 'flip-usb.lock').exists()
        return run.stdout

    boot = ['--boot']
    attempt(boot)  # disabled by default
    toggle.touch()
    attempt(boot, HOLD_B='1')
    assert toggle.exists() and journal.read_text() == name + '\n'
    attempt(boot, name)
    attempt(boot, STALL_BEFORE_EXEC='1')
    assert 'GAME SCRIPT DID NOT START' in (w / 'flip-boot.log').read_text().splitlines()[-1]
    assert toggle.exists() and journal.read_text() == name + '\n'
    for result, reason in [('stall', 'PRESENT VIDEO'), ('no-display', 'OPEN DISPLAY')]:
        attempt(boot, name, result)
        assert reason in (w / 'flip-boot.log').read_text().splitlines()[-1]
    attempt([])  # ordinary launcher restart, same boot
    for result in ('fail', 'signal', 'ok'):  # even exit 0 without opening the display
        attempt(['--resume-game', other, '0'], other, result)
        assert journal.read_text() == name + '\n'
    for result in ('display-fail', 'display-signal'):
        attempt(['--resume-game', other, '0'], other, result)
        assert journal.read_text() == name + '\n', journal.read_text()
        attempt(boot, name)
    # A clean emulator exit can still be followed by a failed device teardown.
    output = attempt(['--resume-game', other, '0'], other, FAIL_UNMOUNT='1')
    assert 'GAME COULD NOT START OR STOPPED' in output, output
    assert journal.read_text() == name + '\n', journal.read_text()
    attempt(boot, name)
    attempt(['--resume-game', other, '0'], other)
    assert journal.read_text().splitlines() == [other, name]
    attempt(boot, other, 'fail')
    assert 'helper: RETROARCH EXIT CODE 7' in (w / 'flip-boot.log').read_text()
    assert toggle.exists() and journal.read_text().splitlines() == [other, name]
    attempt(boot, other)
    toggle.unlink()
    attempt(boot)
    toggle.touch()
    for bad in ('../escape.gb\n', 'truncated.gb', 'not-a-game.txt\n'):
        journal.write_text(bad)
        attempt(boot)
        assert toggle.exists()
    journal.unlink()
    journal.mkdir()  # unreadable as a regular journal
    attempt(boot)
    assert 'GAME HISTORY NOT SAVED' in attempt(['--resume-game', name, '0'], name)
    assert journal.is_dir()
    journal.rmdir()
    journal.write_text(other + '\n' + name + '\n')
    (data / 'ROMs' / other).write_bytes(b'')
    attempt(boot)
    assert toggle.exists()
    (data / 'ROMs' / other).unlink()
    (w / 'flip-data.mounted').unlink()
    attempt(boot)
    assert toggle.exists()
    (w / 'flip-data.mounted').touch()
    attempt(boot)
    assert 'AUTOSTART: ROM:' in (w / 'flip-boot.log').read_text()
    assert toggle.exists()  # don't launch the second entry or disable the preference
    (data / 'ROMs' / other).symlink_to(name)
    attempt(boot)  # never follow links
    (data / 'ROMs' / other).unlink()
    (data / 'ROMs' / other).write_bytes(b'ready')
    (data / '.flip-games-v1').write_text(f'gb\t{name}\ngb\t{other}\n')
    attempt(boot, other)
    print('PASS: one direct game, clean-exit history, missing ROM vs temporary failure')
