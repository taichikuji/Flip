"""Join independent ARM loader/fixture and stock frontend logs by core and fixture."""
from collections import defaultdict
from pathlib import Path
import re
import sys

root, probe, frontend = map(Path, sys.argv[1:])
manifest = Path(__file__).resolve().parents[2] / "scripts/beta2.tsv"
ready, callbacks = {}, {}
cases = defaultdict(list)
for line in probe.read_text().splitlines():
    key, name, status, *detail = line.split(maxsplit=3)
    output = "".join(detail)
    if name == "--identify":
        ready[key] = "yes" if status == "0" else "exit crash" if "READY" in output else "link error"
    else:
        match = re.search(r"frames=(\d+) changes=(\d+) audio=(\d+)", output)
        callbacks[key, name] = "/".join(match.groups()) if match else "–"
        if status != "0":
            callbacks[key, name] += f" ({status})"
for line in frontend.read_text().splitlines():
    key, name, status, *flags = line.split()
    result = {"1": "reject", "-11": "SIGSEGV", "timeout": "timeout"}.get(status, status)
    if status == "0":
        result = "end" if "exit" in flags and "pcm" in flags else "early"
    cases[key].append(f"{name} {callbacks[key, name]} → {result}")

notes = {
    "81": "empty snapshot", "bk": "missing bk/MONIT10.ROM", "bluemsx": "no Machines or Databases",
    "cannonball": "no OutRun chips", "cap32": "no disk, startup only",
    "chailove": "SDL initialization fails in frontend", "dinothawr": "works with upstream data only",
    "ecwolf": "missing ecwolf.pk3 and game data", "freechaf": "stock frontend provides symbols, experimental HLE",
    "freeintv": "blank cart, no firmware", "gearboy": "A, SRAM and state verified, optional dmg_boot.bin / cgb_boot.bin",
    "gearcoleco": "no firmware, boot uncertain", "genesisplusgx": "US CD BIOS missing",
    "gw": "invalid Lua archive", "handy": "header only", "jumpnbump": "no real level data",
    "lutro": "main.lua works in RetroArch, probe lacks perf interface", "mame2000": "synthetic chips crash",
    "mame2003_plus": "CPS2 lacks ssf2.key, Neo Geo lacks BIOS and samples",
    "minivmac": "empty disk", "numero": "no TI ROM or program", "nxengine": "no Cave Story assets",
    "o2em": "o2rom.bin missing", "pcsx_rearmed": "MIPS RAM marker 0x4242",
    "pocketcdg": "generated 440 Hz MP3 alongside CDG", "pokemini": "header only",
    "prboom": "Freedoom, crash in DoomDeinit", "quasi88": "empty D88, N88 ROMs missing",
    "reminiscence": "no Flashback resources", "retro8": "third-party Lua palette test",
    "scummvm": "menu only", "theodore": "empty cartridge", "tyrquake": "empty PAK, missing gfx.wad",
    "vaporspec": "blank input exits without frames", "vecx": "header stub", "vemulator": "blank VMU",
    "x1": "empty D88", "xrick": "no game data",
}
print("|Core / reported version|Init|Probe → RetroArch|Limit / evidence|Firmware paths in info|License in info|")
print("|---|---|---|---|---|---|")
for row in manifest.read_text().splitlines():
    key, _, _, _, _, _, _, _, version = row.split("\t")
    info = (root / f"usr/share/libretro/{key}_libretro.info").read_text()
    fields = dict(re.findall(r'^(\w+)\s*=\s*"([^"]*)"', info, re.M))
    firmware = ", ".join(value for name, value in fields.items() if re.fullmatch(r"firmware\d+_path", name))
    assert cases[key], key
    cells = [f"`{key}` {version}", ready[key], "<br>".join(cases[key]), notes.get(key, "–"),
             firmware or "–", fields["license"]]
    print("|" + "|".join(cell.replace("|", "/") for cell in cells) + "|")
