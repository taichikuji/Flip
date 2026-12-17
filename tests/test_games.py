"""Exercise the RetroArch runner, isolated launch settings and save paths."""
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
                        file = data / "BIOS" / bios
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

    catalog = root / "systems"
    catalog.write_text("gearboy\tGearboy\tgb|gbc\nfceumm\tFCEUmm\tnes\n")
    runner.write_text(runner.read_text().replace("/usr/share/libretro/systems", str(catalog)))
    workdir = root / "session"
    workdir.mkdir()
    (data / "BIOS/Personal").mkdir()
    (data / "BIOS/Personal/dmg_boot.bin").write_bytes(bytes(256))
    env["FLIP_GAME_WORK"] = str(workdir)
    original = cfg.read_text()
    result = subprocess.run(["sh", runner, name, "gearboy", "Personal", "2"],
                            env=env, text=True, capture_output=True, check=True)
    assert result.stdout.splitlines() == [
        "--config", str(workdir / "global.cfg"), "--appendconfig", str(workdir / "game.cfg"),
        "-L", str(core), "-s", f"{home}/saves/{name}/", "-S", f"{home}/states/{name}/", str(rom)]
    assert (workdir / "game.cfg").read_text() == (
        f'system_directory = "{data}/BIOS/Personal"\ncore_options_path = "{workdir}/gearboy.opt"\n'
        'game_specific_options = "false"\nglobal_core_options = "true"\nvideo_dingux_ipu_keep_aspect = "false"\n'
        'video_scale_integer = "false"\n')
    assert cfg.read_text() == original
    for args, reason in [
        ([name, "fceumm", "@", "0"], "incompatible"),
        ([name, "gearboy", "../escape", "0"], "Invalid BIOS"),
        ([name, "gearboy", "Missing", "0"], "BIOS pack not found"),
        ([name, "gearboy", "@", "9"], "Invalid display"),
    ]:
        result = subprocess.run(["sh", runner, *args], env=env, text=True, capture_output=True)
        assert result.returncode == 1 and reason in (workdir / "game-error").read_text(), result
    print("PASS: game paths, SRAM/state separation, BIOS/core errors and disposable launch config")
