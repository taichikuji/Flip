"""Run both sides of the Games handoff with ordinary files, no devices."""
import os
from pathlib import Path
import subprocess
import tempfile

etc = Path(__file__).resolve().parents[1] / "rootfs/etc"
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    data = root / "flip-data"
    home = data / "RetroArch"
    games = data / "ROMs"
    name = "GB A/Title $(false).GbC"
    rom = games / name
    rom.parent.mkdir(parents=True)
    rom.write_bytes(bytes(32768))
    core = root / "gearboy_libretro.so"
    runner = root / "runner"
    frontend = root / "retroarch"
    frontend.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\nexit "${EXIT:-0}"\n')
    frontend.chmod(0o755)
    runner.write_text((etc / "flip-game").read_text()
                      .replace("/run/", work + "/").replace("/usr/lib/libretro/", work + "/")
                      .replace("/bin/retroarch", str(frontend)).replace("/bin/busybox ", "")
                      .replace("/etc/retroarch.cfg", str(etc / "retroarch.cfg")))
    env = dict(os.environ, HOME=str(home))

    def run(path, rc=0):
        result = subprocess.run(["sh", runner, path], env=env, text=True, capture_output=True)
        assert result.returncode == rc, result
        return result.stderr if rc else result.stdout.splitlines()

    assert "core missing" in run(name, 1)
    core.write_bytes(bytes(32768))
    for bad in ("../escape.gb", "/a.gb", "nested/../a.gb", "bad#name.gb", "file.zip", "gone.gb"):
        assert run(bad, 1)
    cfg = home / "retroarch.cfg"
    assert run(name) == ["--config", str(cfg), "-L", str(core), "-s", f"{home}/saves/{name}/",
                         "-S", f"{home}/states/{name}/", str(rom)]
    assert cfg.read_bytes() == (etc / "retroarch.cfg").read_bytes()
    cfg.write_text('fps_show = "true"\n')
    for folder in ("saves", "states"):
        (home / folder / name / "keep").write_text("saved")
    other = "Title $(false).gb"
    (games / other).write_bytes(bytes(32768))
    run(other)
    run(name)
    for folder in ("saves", "states"):
        assert (home / folder / other).is_dir()
        assert (home / folder / name / "keep").read_text() == "saved"
    assert cfg.read_text() == 'fps_show = "true"\n'
    options = home / ".retroarch/config/Gearboy/Gearboy.opt"
    options.parent.mkdir(parents=True)
    for flag in (0, 0x80, 0xc0, 0x81):
        for path in (name, other):
            cartridge = bytearray(32768)
            cartridge[0x143] = flag
            (games / path).write_bytes(cartridge)
            for model in ("Auto", "Game Boy DMG", "Game Boy Advance"):
                color = flag in (128, 192) and model != "Game Boy DMG"
                for dmg, gbc in ((False, False), (False, True), (True, False), (True, True)):
                    options.write_text(f'gearboy_model = "{model}"\n'
                                       f'gearboy_bootrom_dmg = "{"Enabled" if dmg else "Disabled"}"\n'
                                       f'gearboy_bootrom_gbc = "{"Enabled" if gbc else "Disabled"}"\n')
                    if (gbc if color else dmg):
                        bios = "cgb_boot.bin" if color else "dmg_boot.bin"
                        assert bios in run(path, 1)
                        file = home / "system" / bios
                        file.write_bytes(bytes(2304 if color else 256))
                        run(path)
                        file.unlink()
                    else:
                        run(path)
    folder_opt = options.with_name("GB A.opt")
    game_opt = options.with_name("Title $(false).opt")
    folder_opt.write_text('gearboy_bootrom_dmg = "Disabled"\n')
    run(name)
    game_opt.write_text('gearboy_bootrom_dmg = "Enabled"\n')
    assert game_opt.name in run(name, 1)
    options.unlink()
    cfg.write_text('game_specific_options = "false"\n')
    run(name)

    gate = root / "gate"
    gate.write_text((etc / "flip-explorer").read_text().replace("/run/", work + "/")
                    .replace("/bin/flip-explorer --games", 'printf "%s" "$GAME"')
                    .replace('/bin/flip-homebrew --game', f'sh "{runner}"'))
    (root / "flip-data.mounted").touch()
    for selected, code in [("", 0), (name, 0), (name, 7)]:
        result = subprocess.run(["sh", gate, "--games"], capture_output=True, text=True,
                                env=dict(env, GAME=selected, EXIT=str(code)))
        assert result.returncode == code and not (root / "flip-usb.lock").exists(), result
        assert (str(rom) in result.stdout) == bool(selected)
    (root / "flip-usb.ffs").touch()
    result = subprocess.run(["sh", gate, "--games"], capture_output=True, text=True, env=env)
    assert result.returncode and "USB Off" in result.stdout and not (root / "flip-usb.lock").exists()
    print("PASS: game paths, SRAM/state separation, config, BIOS/core errors, MTP and return status")
