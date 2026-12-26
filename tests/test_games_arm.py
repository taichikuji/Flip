"""Restored SYSTEM + SDL dummy + ALSA null. Double R1 must not exit; then quit via SDL."""
from pathlib import Path
import hashlib
import os
import subprocess
import sys
import tempfile

root, headers = (Path(arg).resolve() for arg in sys.argv[1:3])
tests = Path(__file__).resolve().parent
sys.path.insert(0, str(tests.parent / "scripts"))
from build import REFERENCE_CORES, source_built_cores

frontend = root / "bin/retroarch"
core = root / "usr/lib/libretro/gearboy_libretro.so"
notices = root / "usr/share/licenses/retroarch"
meta = root / "usr/share/libretro"
required = ["RetroArch.md", "RetroArch-components.txt", "RetroArch-GPL-3.0.txt", "alsa-lib-LGPL-2.1.txt",
            "libretro-core-info-MIT.txt", "Gambatte-COPYING.txt"]
records = (tests.parent / "scripts/beta2.tsv").read_text().splitlines()
candidate = (notices / "gpSP-BUILD-INFO.txt").is_file()
bundle = len(sys.argv) == 5 and sys.argv[3] == "--bundle-manifest"
if bundle:
    required += ["Beta2.md"]
    selected = set((tests.parent / "scripts/bundle-cores.txt").read_text().split())
    subprocess.run([sys.executable, tests.parent / "scripts/check-games-licenses.py",
                    "--public-core-preflight", root, "--bundle-manifest", sys.argv[4]], check=True)
elif len(list(core.parent.iterdir())) == len(records):
    required += ["Beta2.md"]
    selected = None
else:
    selected = set((tests.parent / "scripts/standard-cores.txt").read_text().split())
    if candidate:
        selected.add("gpsp")
        required += ["BUSYBOX-COPYRIGHT.txt", "musl-COPYRIGHT.txt",
                     "alsa-utils-GPL-2.0.txt", "umtprd-GPL-3.0.txt"]
    assert {p.name for p in core.parent.iterdir()} == {f"{key}_libretro.so" for key in selected}
for name in required:
    assert (notices / name).read_bytes() == (tests.parent / "licenses" / name).read_bytes(), name
overrides = {}
if candidate:
    assert selected == {"gambatte", "gearboy", "gpsp"}
    assert {row.split("\t")[0] for row in (notices / "beta2-sources.tsv").read_text().splitlines()} == selected
    assert hashlib.sha256((notices / "gpSP-COPYING.txt").read_bytes()).hexdigest() == (
        "8177f97513213526df2cf6184d8ff986c675afb514d4e68a404010521b880643")
    overrides["gpsp"] = REFERENCE_CORES["gpsp"]
elif bundle:
    assert all((notices / name).is_file() for name in ("gpSP-COPYING.txt", "beta2-sources.tsv"))
    for folder in ("gpsp", "picodrive", "snes9x2002"):
        assert any((notices.parent / "dev25" / folder).iterdir())
    overrides = REFERENCE_CORES
rebuilt = set(source_built_cores()) if bundle else set()
catalog = []
for line in records:
    key, title, formats, digest, _, info_digest, *_ = line.split("\t")
    if selected is not None and key not in selected:
        continue
    if key in overrides:
        digest, label = overrides[key]
        title = label or title
    catalog.append("\t".join((key, title, formats)))
    if key not in rebuilt:  # Preflight checked rebuilt cores against this build’s manifest.
        assert hashlib.sha256((core.parent / f"{key}_libretro.so").read_bytes()).hexdigest() == digest
    assert hashlib.sha256((meta / f"{key}_libretro.info").read_bytes()).hexdigest() == info_digest
assert (meta / "systems").read_text().splitlines() == catalog
assert (meta / "consoles").read_bytes() == (tests.parent / "scripts/consoles.tsv").read_bytes()
assert hashlib.sha256(frontend.read_bytes()).hexdigest() == "f85e067ea06738159f8e81827ca34c8326dd13c09422a2e2a91bf31a6a7efdb1"
assert hashlib.sha256(core.read_bytes()).hexdigest() == "42a0c1f4af3c7bcf149c31fac0ffececd3f08df500914816d29c4afd3f2c3679"
with tempfile.TemporaryDirectory() as work:
    data = Path(work).resolve()
    alsa = tests / "alsa-null.conf"
    home = data / "RetroArch"
    game = data / "ROMs/GB/Probe (1).gb"
    game.parent.mkdir(parents=True)
    subprocess.run([sys.executable, tests / "gb_probe.py", game], check=True)
    keys = data / "keys.so"
    subprocess.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s",
                    "-shared", "-fPIC", "-Os", f"-I{headers}", tests / "game_keys.c", "-o", keys], check=True)
    home.mkdir()
    (data / "BIOS").mkdir()
    cfg = home / "retroarch.cfg"
    defaults = (root / "etc/retroarch.cfg").read_text().replace("/run/flip-data", str(data))
    cfg.write_text(defaults + 'audio_device = "null"\n')
    # Optional A/B test. The installed frontend above must still match stock.
    version = "1.16.0"
    if not bundle and len(sys.argv) == 5:
        frontend, version = Path(sys.argv[3]).resolve(), sys.argv[4]
    for launch in range(4):
        if launch == 3:
            game = game.with_suffix(".gbc")
            subprocess.run([sys.executable, tests / "gb_probe.py", game], check=True)
        name = game.relative_to(data / "ROMs")
        saves, states = (home / section / name for section in ("saves", "states"))
        for d in (saves, states):
            d.mkdir(parents=True, exist_ok=True)
        if launch == 2:
            cfg.write_text(cfg.read_text().replace('savestate_auto_load = "false"', 'savestate_auto_load = "true"'))
        run = subprocess.run(["qemu-arm", "-cpu", "arm926", "-L", root,
            "-E", f"LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo", "-E", f"LD_PRELOAD={keys}",
            frontend, "-v", "--config", cfg, "-L", core, "-s", f"{saves}/", "-S", f"{states}/", game],
            env=dict(os.environ, HOME=str(home), SDL_VIDEODRIVER="dummy",
                     ALSA_CONFIG_PATH=str(alsa)),
            cwd=home, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30)
        log = run.stdout
        assert run.returncode == 0 and f"Version: {version}" in log, log
        assert "FLIP TEST: survived double R1" in log, log
        assert 'Found input driver: "sdl"' in log and 'Initialized PLAYBACK device "null"' in log, log
        assert "Auto save state to" in log and "Saved successfully" in log, log
        sram = (saves / "Probe (1).srm").read_bytes()
        assert len(sram) == 8192 and sram[0] == (0, 1, 1, 0)[launch], sram[:8]
        assert sram[1] == 0x42, "Game did not receive A"
        assert (states / "Probe (1).state.auto").stat().st_size
        assert 'input_player1_up = "up"' in cfg.read_text()
        assert (home / ".retroarch/config/Gearboy/Gearboy.opt").is_file()
        if launch == 2:
            assert any("Auto-loading save state" in line and "succeeded" in line
                       for line in log.splitlines()), log
        print(f"PASS ARM launch {launch+1}, R1 preserved, SRAM[0]={sram[0]}, state load={launch == 2}")
