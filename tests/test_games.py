"""Generic RetroArch adapter: argv, stable saves, and isolated launch options."""
import os
from pathlib import Path
import subprocess
import tempfile

etc = Path(__file__).resolve().parents[1] / "rootfs/etc"
defaults = dict(line.split(" = ", 1) for line in (etc / "retroarch.cfg").read_text().splitlines())
assert defaults["input_exit_emulator"] == '"nul"'
assert [defaults[f"input_player1_{key}"] for key in ("l", "r", "l2", "r2")] == [
    '"tab"', '"backspace"', '"pageup"', '"pagedown"']
assert defaults["input_menu_toggle"] == '"rctrl"'
assert defaults["video_dingux_ipu_keep_aspect"] == '"true"'
assert defaults["video_scale_integer"] == '"false"'
assert defaults["audio_out_rate"] == '"32000"'
assert defaults["audio_latency"] == '"64"'
assert defaults["audio_resampler"] == '"nearest"'
mix = etc / "retroarch-filters/gba-mix.filt"
assert 'upscale_mix_240x160_320x240_keep_aspect = "1"' in mix.read_text()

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
    gambatte = root / "gambatte_libretro.so"
    (root / "systems").write_text("gearboy\tGearboy\tgb|gbc\ngambatte\tGambatte\tgb|gbc\nnescore\tNES\tnes\n")
    runner = root / "runner"
    frontend = root / "retroarch"
    frontend.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\n')
    frontend.chmod(0o755)
    runner.write_text((etc / "flip-game").read_text()
                      .replace("/run/", work + "/").replace("/usr/lib/libretro/", work + "/")
                      .replace("/usr/share/libretro", work)
                      .replace("/bin/retroarch", str(frontend)).replace("/bin/busybox ", "")
                      .replace("/etc/retroarch.cfg", str(etc / "retroarch.cfg"))
                      .replace("/etc/flip-retroarch", str(etc / "flip-retroarch")))
    env = dict(os.environ, HOME=str(home))

    def run(path, rc=0, core_id="gearboy", bios="@", aspect="0"):
        result = subprocess.run(["sh", runner, path, core_id, bios, aspect],
                                env=env, text=True, capture_output=True)
        assert result.returncode == rc, result
        return result.stderr if rc else result.stdout.splitlines()

    assert "core missing" in run(name, 1)
    core.write_bytes(bytes(32768))
    gambatte.write_bytes(bytes(32768))
    for bad in ("../escape.gb", "/a.gb", "nested/../a.gb", "bad#name.gb", "file.zip", "gone.gb"):
        assert run(bad, 1)
    cfg = home / "retroarch.cfg"
    assert run(name) == ["--config", str(cfg), "-L", str(core), "-s", f"{home}/saves/{name}/",
                         "-S", f"{home}/states/{name}/", str(rom)]
    assert cfg.read_bytes() == (etc / "retroarch.cfg").read_bytes()
    # Interrupted first launch can leave an empty configuration on DATA.
    for folder in ("saves", "states"):
        (home / folder / name / "keep").write_text("saved")
    cfg.write_bytes(b"")
    cfg.with_suffix(".cfg.new").write_text("incomplete")
    assert run(name)[0:3] == ["--config", str(cfg), "-L"]
    assert cfg.read_bytes() == (etc / "retroarch.cfg").read_bytes()
    assert not cfg.with_suffix(".cfg.new").exists()
    for folder in ("saves", "states"):
        assert (home / folder / name / "keep").read_text() == "saved"
    cfg.unlink()
    cfg.mkdir()
    assert "Check DATA/RetroArch/retroarch.cfg" in run(name, 1)
    assert not list(cfg.iterdir())
    cfg.rmdir()
    custom = f'system_directory = "{data}/RetroArch/system"\nfps_show = "true"\n'
    cfg.write_text(custom)
    other = "Title $(false).gb"
    (games / other).write_bytes(bytes(32768))
    run(other)
    run(name, core_id="gambatte")
    for folder in ("saves", "states"):
        assert (home / folder / other).is_dir()
        assert (home / folder / ".cores/gambatte" / name).is_dir()
        assert (home / folder / name / "keep").read_text() == "saved"
    assert cfg.read_text() == custom

    workdir = root / "session"
    workdir.mkdir()
    (data / "BIOS/Personal").mkdir()
    env["FLIP_GAME_WORK"] = str(workdir)
    original = cfg.read_text()
    result = run(name, bios="Personal", aspect="2")
    assert result == [
        "--config", str(workdir / "global.cfg"), "--appendconfig", str(workdir / "game.cfg"),
        "-L", str(core), "-s", f"{home}/saves/{name}/", "-S", f"{home}/states/{name}/", str(rom)]
    assert (workdir / "game.cfg").read_text() == (
        'rgui_show_start_screen = "false"\n'
        f'system_directory = "{data}/BIOS/Personal"\ncore_options_path = "{home}/retroarch-core-options.cfg"\n'
        'video_dingux_ipu_keep_aspect = "false"\nvideo_scale_integer = "false"\n'
        'video_filter = ""\nvideo_dingux_rs90_softfilter_type = "0"\n')
    for aspect, integer, filter_path, interpolation in [
        ("1", "false", "", 0), ("3", "true", "", 0),
        ("4", "false", "/etc/retroarch-filters/gba-mix.filt", 0), ("5", "false", "", 1),
    ]:
        assert run(name, aspect=aspect)[:4] == result[:4]
        settings = (workdir / "game.cfg").read_text()
        assert 'video_dingux_ipu_keep_aspect = "true"' in settings
        assert f'video_scale_integer = "{integer}"' in settings
        assert f'video_filter = "{filter_path}"' in settings
        assert f'video_dingux_rs90_softfilter_type = "{interpolation}"' in settings
    assert cfg.read_text() == original
    assert not list(workdir.glob("*.opt"))
    for core_id, bios, aspect, reason in [
        ("nescore", "@", "0", "incompatible"),
        ("gearboy", "../escape", "0", "Invalid BIOS"),
        ("gearboy", "Missing", "0", "BIOS pack not found"),
        ("gearboy", "@", "9", "Invalid display"),
    ]:
        assert reason in run(name, 1, core_id, bios, aspect)
        assert reason in (workdir / "game-error").read_text()
    (root / "systems").open("a").write("pcsx_rearmed\tPS1\tcue\n")
    (root / "pcsx_rearmed_libretro.so").write_bytes(b"core")
    (games / "Disc.cue").write_text("disc")
    cfg.write_text('savestate_auto_save = "true"\n')
    assert run("Disc.cue", core_id="pcsx_rearmed")[:4] == result[:4]
    assert 'savestate_auto_save = "false"' in (workdir / "game.cfg").read_text()
    assert cfg.read_text() == 'savestate_auto_save = "true"\n'
    assert run(name)[0:3] == ["--config", str(cfg), "-L"]
    (root / "systems").open("a").write("reminiscence\tFlashback\tmap\n")
    (root / "reminiscence_libretro.so").write_bytes(b"core")
    flashback = games / "Flashback"
    flashback.mkdir()
    (flashback / "level1.map").write_bytes(b"fixture")
    assert "missing FB_TXT.FNT" in run("Flashback/level1.map", 1, "reminiscence")
    for asset in ("fb_txt.fnt", "global.icn", "global.spc", "perso.spr", "perso.off", "logos.cmd", "logos.pol", "engcine.txt", "engcine.bin"):
        (flashback / asset).write_bytes(b"fixture")
    assert run("Flashback/level1.map", core_id="reminiscence")[-1] == str(flashback / "level1.map")
    (flashback / "engcine.bin").unlink()
    (flashback / "fr_cine.txt").write_bytes(b"fixture")
    (flashback / "fr_cine.bin").write_bytes(b"fixture")
    assert "missing cinematic resources" in run("Flashback/level1.map", 1, "reminiscence")
    (flashback / "fb_txt.fnt").unlink()
    (flashback / "demo_uk.aba").write_bytes(b"fixture")
    assert run("Flashback/level1.map", core_id="reminiscence")[-1] == str(flashback / "level1.map")
    print("PASS: legacy Flashback missing startup data rejected; full PC/demo layouts allowed")
    print("PASS: v1.0.0 save paths, isolated display and firmware, per-core auto-state defaults")
