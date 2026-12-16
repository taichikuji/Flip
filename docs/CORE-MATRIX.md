# Original V90 · runtime evaluation

Baseline [a18b11b](https://github.com/taichikuji/Flip/tree/a18b11b2116823b7d038230383d7a2633a3685d2), 5.15.141-miyoo-flip. No V90 available. **Unknown** means no on-device FPS, audio or RAM measurements. **ARM** means a synthetic cartridge in user-mode QEMU ARM926 with dummy SDL video and null ALSA audio. See [test procedure](RETROARCH.md). Neither result qualifies a platform for release.

Evidence keys below identify files in [libretro-core-info at 949b1ff](https://github.com/libretro/libretro-core-info/tree/949b1ff9db5ff6790e78c874c6a16dbe5cf3bb21). Append `_libretro.info` to each key. These are candidate metadata, subject to checking each actual source revision, dependencies and firmware rights before distribution. No commercial games, firmware or keys supplied.

|Platform|Candidate / evidence key|Observed|Firmware and license notes|Default recommendation|
|---|---|---|---|---|
|PS1|pcsx_rearmed|Unknown|GPLv2, HLE or matching scph5500/1/2.bin|Hold for sustained 3D, CD audio, memory card and RAM tests|
|NES / Famicom|quicknes|Unknown|No cartridge BIOS. Metadata LGPLv2.1+, Beta 2 recipe and LICENSE say GPLv2. Check file headers and mappers|Hold|
|GB / GBC|gearboy|GB and GBC ARM probes|GPLv3+, optional dmg_boot.bin / cgb_boot.bin|First test image only|
|GBA|gpsp|Unknown|GPLv2, require gba_bios.bin for evaluation|Hold|
|SNES|snes9x2002|Unknown|Non-commercial, check enhancement chip data|Hold for heavy scenes, scrolling and audio|
|Master System / Game Gear|genesis_plus_gx|Unknown|Non-commercial, optional startup ROMs|Hold|
|Mega Drive|picodrive|Unknown|MAME-derived terms, audit components, no standard cart BIOS|Hold|
|Sega CD|picodrive|Unknown|Same terms, matching bios_CD_U/E/J.bin|Hold for disc seeks, CDDA sync and sustained load|
|PC Engine / TurboGrafx-16|mednafen_pce_fast|Unknown|GPLv2, HuCards need no CD System Card|Hold|
|Neo Geo AES / MVS|fbalpha2012_neogeo|Unknown|Non-commercial, matching neogeo.zip and set revision|Hold for memory and mode checks|
|Neo Geo Pocket / Color|mednafen_ngp|Unknown|GPLv2+, no required BIOS listed|Hold|
|WonderSwan / Color|mednafen_wswan|Unknown|GPLv2+, no required BIOS listed|Hold for rotation and inputs|
|Atari 2600|stella2014|Unknown|GPLv2, no BIOS listed|Hold|
|Atari 7800|prosystem|Unknown|GPLv2+, optional 7800 BIOS (U).rom|Hold|
|ColecoVision|gearcoleco|Unknown|GPLv3, colecovision.rom|Hold for keypad mapping|
|Commodore 64|vice_x64|Unknown|GPLv2, audit embedded machine ROMs, optional JiffyDOS separate|Hold|
|ZX Spectrum|fuse|Unknown|GPLv3, check model ROM rights including optional Pentagon / TR-DOS|Hold|
|MSX|bluemsx|Unknown|GPLv2, requires Machines and Databases, check ROM rights|Hold|
|PICO-8|fake08|Unknown|MIT plus dependencies, check cart rights|Hold for API and cart accuracy|
|Arcade MAME|mame2000|Unknown|MAME legacy terms, matching 0.37b5 sets and system files|Hold per game|
|Arcade CPS1 / CPS2|fbalpha2012_cps1 / fbalpha2012_cps2|Unknown|Non-commercial, revision-specific parent, clone and board data|Hold per board and game|

[Lexaloffle](https://www.lexaloffle.com/pico-8.php) offers a proprietary runtime for Windows, Mac, Linux and Raspberry Pi. That does not establish ARMv5 musl support or redistribution rights. [FAKE-08](https://github.com/jtothebell/fake-08) is an independent implementation with standalone handheld builds and an early libretro port. No official PICO-8 core assumed. Check both .p8 and .p8.png using redistributable examples.

Compare repeated ten-minute runs of the same hashed content on the original V90, including the busiest scenes, frame pacing, dropped audio, RAM minima and return to Home. Record exact system, core, region and settings. A title screen alone qualifies nothing.
