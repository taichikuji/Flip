"""Exercise the full bundle core selection and actual installation path."""
from pathlib import Path
import re
import sys
import tempfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import build

stock = build.selected_cores(True)
selected = build.selected_cores(True, bundle=True)
keys = {r[0] for r in selected}
excluded = {'xrick', 'reminiscence'}
rebuilt_keys = set(build.source_built_cores())
assert rebuilt_keys == {'2048', '81', 'bluemsx', 'cap32', 'race', 'theodore', 'vecx', 'freechaf', 'freeintv', 'jumpnbump', 'numero', 'prboom', 'tyrquake', 'mame2000', 'picodrive', 'snes9x2002'}
assert len(stock) == 70 and len(selected) == len(keys) == 68
assert {r[0] for r in stock} - keys == excluded
assert {r[0] for r in build.selected_cores(False)} == {'gambatte', 'gearboy'}
assert {r[0] for r in build.selected_cores(False, True)} == {'gambatte', 'gearboy', 'gpsp'}
assert {'gpsp', 'mgba', 'gambatte', 'snes9x2002', 'picodrive', 'pcsx_rearmed'} <= keys

# Factory preferences are ordered in the catalog, not baked into core binaries.
console_rows = {row[0]: row for row in (line.split('\t') for line in
                (build.SCRIPTS / 'consoles.tsv').read_text().splitlines() if not line.startswith('#'))}
assert {k: row[5] for k, row in console_rows.items() if len(row) > 5} == {
    'gb': 'soft', 'gbc': 'soft', 'gba': 'mix'}
expected_defaults = {
    'gb': 'gambatte', 'gbc': 'gambatte', 'gba': 'gpsp', 'nes': 'fceumm',
    'snes': 'snes9x2002', 'megadrive': 'picodrive', 'segacd': 'picodrive',
    'sega32x': 'picodrive', 'sms': 'picodrive', 'gg': 'genesisplusgx',
    'sg1000': 'genesisplusgx', 'arcade': 'mame2000', 'atari5200': 'a5200',
    'msx': 'fmsx', 'ps1': 'pcsx_rearmed',
}
for system, core in expected_defaults.items():
    candidates = console_rows[system][2].split('|')
    assert candidates[0] == core and set(candidates) <= keys
assert set(console_rows['arcade'][2].split('|')) == {'mame2000', 'mame2003', 'mame2003_plus'}
print('PASS: V90 factory core priorities, alternatives still installed')

with tempfile.TemporaryDirectory() as workdir:
    work = Path(workdir)
    root = work / 'root'
    for folder in ('bin', 'usr/lib', 'usr/share'):
        (root / folder).mkdir(parents=True)
    main = work / 'main.btrfs'
    main.touch()
    rebuilt = {}
    for key in rebuilt_keys:
        directory = work / key
        directory.mkdir()
        (directory / (key + '_libretro.so')).write_bytes(('rebuilt ' + key).encode())
        rebuilt[key] = directory
    overrides = work / 'reference'
    overrides.mkdir()
    for key in build.REFERENCE_CORES:
        (overrides / (key + '_libretro.so')).write_bytes(b'override')

    def restore(*args):
        assert args[:3] == ('btrfs', 'restore', '--path-regex')
        expression = re.compile(args[3])
        dest = args[-1]
        (dest / 'emus/retroarch').mkdir(parents=True)
        (dest / 'emus/retroarch/retroarch').touch()
        for path in ('.retroarch/cores', '.retroarch/core_info'):
            (dest / path).mkdir(parents=True)
        for key, _, _, _, info, *_ in stock:
            core = f'/.retroarch/cores/{key}_libretro.so'
            meta = f'/.retroarch/core_info/{info}_libretro.info'
            if expression.fullmatch(core):
                assert key not in excluded | rebuilt_keys
                (dest / core[1:]).write_bytes(b'stock')
            if expression.fullmatch(meta):
                (dest / meta[1:]).touch()

    with patch.object(build, 'run', side_effect=restore), patch.object(build, 'check_hash'):
        build.install_games(main, root, work, True, overrides, rebuilt_cores=rebuilt)
    cores = root / 'usr/lib/libretro'
    assert {p.name.removesuffix('_libretro.so') for p in cores.iterdir()} == keys
    meta = root / 'usr/share/libretro'
    assert {line.split('\t', 1)[0] for line in (meta / 'systems').read_text().splitlines()} == keys
    assert {p.name.removesuffix('_libretro.info') for p in meta.glob('*.info')} == keys
    for key in rebuilt_keys:
        assert (cores / (key + '_libretro.so')).read_bytes() == ('rebuilt ' + key).encode()
    assert (cores / 'gpsp_libretro.so').read_bytes() == b'override'
    assert not main.exists()
print('PASS: 68 selected bundle cores, no excluded or replaced stock binaries, compact profiles unchanged')
