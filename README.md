# Flip

Flip is an offline operating system for the **original Powkiddy V90**. It
combines a launcher for games with a native MP3 player, file explorer and
terminal. Bring your own games and, where required, BIOS files.

Download the flashable image from [GitHub Releases](https://github.com/taichikuji/Flip/releases),
not the “Source code” archive. [Flash a microSD](docs/GETTING-STARTED.md#flash-the-microsd)
and follow the [first-boot guide](docs/GETTING-STARTED.md#1-first-boot).
Flashing erases the selected card.

## Documentation

| If you want to… | Read |
| --- | --- |
| Find your way, copy files or use Explorer and Terminal | [Getting started](docs/GETTING-STARTED.md) |
| Play games or configure cores, BIOS and saves | [Games](docs/RETROARCH.md) |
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
