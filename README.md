<p align="center">
  <img src="docs/renders/readme/boot-banner.png" alt="Flip boot logo" width="640">
</p>

# Flip

Flip is an offline operating system for the **original Powkiddy V90**. It
combines a launcher for games with a native MP3 player, file explorer and
terminal. Bring your own games and, where required, BIOS files.

Flip v1.0.0 is the first supported release. Download the flashable image from [GitHub Releases](https://github.com/taichikuji/Flip/releases),
not the “Source code” archive. [Flash a microSD](docs/GETTING-STARTED.md#flash-the-microsd)
and follow the [first-boot guide](docs/GETTING-STARTED.md#1-first-boot).
Flashing erases the selected card.

## Feedback & contributions

Found a problem or have an idea? [Browse existing issues](https://github.com/taichikuji/Flip/issues),
[report a bug](https://github.com/taichikuji/Flip/issues/new?template=bug_report.md),
or [request a feature](https://github.com/taichikuji/Flip/issues/new?template=feature_request.md).
Pull requests are welcome; see the [repository instructions](AGENTS.md).

## Screenshots

Native 320×240 frames from Flip's on-device UI renderer, using sample data.

| Home | Game library |
| :---: | :---: |
| ![Home showing the available systems](docs/renders/readme/home.png) | ![Game library showing example Game Boy titles](docs/renders/readme/games-list.png) |
| **Game options** | **Music player** |
| ![Per-game options for core, BIOS and display](docs/renders/readme/games-options.png) | ![Music player with cassette artwork and playback controls](docs/renders/readme/music-playing.png) |
| **File explorer** | **Settings** |
| ![File explorer showing the DATA partition](docs/renders/readme/explorer.png) | ![Settings menu](docs/renders/readme/settings.png) |

## Documentation

| If you want to… | Read |
| --- | --- |
| Find your way, copy files or use Explorer and Terminal | [Getting started](docs/GETTING-STARTED.md) |
| Play games or configure cores, BIOS and saves | [Games](docs/RETROARCH.md) |
| Tune game performance and battery life | [CPU frequency recommendations](docs/RETROARCH.md#cpu-frequency-by-core-original-v90-family) · [Physical GBA test](docs/TESTING.md#gba-cpu-frequency-comparison) |
| Play MP3s, change volume or remap buttons | [Music and audio](docs/MUSIC.md) |
| Customize the launcher or add homebrew | [Launcher and apps](docs/LAUNCHER.md) |
| Use USB, understand the SD layout or troubleshoot boot | [USB](docs/USB.md) · [Storage](docs/STORAGE.md) · [Diagnostics](docs/DIAGNOSTICS.md) |
| Build or understand the system | [Build](docs/BUILD.md) · [Architecture](docs/ARCHITECTURE.md) · [Upstream sources and notices](docs/UPSTREAM.md) |
| Check what was tested or find work in progress | [Testing and experiments](docs/TESTING.md) · [Checklist](checklist.md) |
| Contribute | [Repository instructions](AGENTS.md) |

## Repository layout

[src/](src/) contains native apps and tools, [rootfs/](rootfs/) is the image
overlay, [scripts/](scripts/) and [kernel/](kernel/) build the image, and
[tests/](tests/) contains automated checks. `./build.sh` writes to `dist/`
by default. See [licenses/](licenses/) for upstream notices.
