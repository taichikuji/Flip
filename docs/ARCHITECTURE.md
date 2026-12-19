# Flip architecture and source map

Start with [BUILD.md](BUILD.md) from a fresh clone. Everything written for Flip
lives in this repository. A standard build needs no prior Flip image or
attached V90; the full bundle has separate inputs documented in BUILD.md. The build downloads and verifies published upstream
inputs. [kernel/build.sh](../kernel/build.sh) compiles Linux and its modules
together. The image retains the upstream SPL, U-Boot and V90 DTB. See
[UPSTREAM.md](UPSTREAM.md) for revisions and licenses.

## What runs today

| Area | Source | What to keep intact |
| --- | --- | --- |
| Image assembly | [build.sh](../build.sh), [build.py](../scripts/build.py) | Pinned inputs, ARM926 build, and the original SPL offset. The builder writes a new image file, never a disk. |
| Boot and splash | [boot.cmd](../scripts/boot.cmd), [splash.py](../scripts/splash.py), [flip-init](../rootfs/etc/flip-init) | Reuse the matching musl-release boot chain. The boot script uses U-Boot’s in-memory V90 settings. The root stays read-only. |
| Built-in tools | [menu.c](../src/menu.c), [screen.c](../src/screen.c), [inittab](../rootfs/etc/inittab) | BusyBox init runs flip-home after storage and sound setup; the menu reads ARM32 keypad events and renders through the framebuffer. |
| Data volume | [storage.c](../src/storage.c), [flip-data](../rootfs/etc/flip-data) | Only a verified Flip boot card may gain DATA as partition 4, after the dedicated swap partition. Keep existing data and the noexec mount. Explicitly selected scripts run through an unprivileged shell. |
| USB | [flip-usb](../rootfs/etc/flip-usb), [flip-checkpoint](../rootfs/etc/flip-checkpoint) | USB starts off. Serial is explicit trusted-host development access; MTP shares the mounted SD DATA partition. Explorer holds the USB switch lock while open. |

## Launcher boundary

BusyBox init runs [flip-home](../rootfs/etc/flip-home) on tty1. It attempts
`/bin/flip-launcher` once per boot, without waiting for input. If the launcher fails or is
missing, init starts the independent built-in tools instead.
The marker belongs to tmpfs, not the SD card. The normal launcher stays
in the foreground with no extra supervisor. Settings temporarily runs the
existing tools binary, while power, USB, and recovery remain in the base.

[launcher.c](../src/launcher.c) uses the same framebuffer and input helpers as
the tools. It polls the battery on a slow timer. The center button blanks
only the backlight and consumes the wake key. See [LAUNCHER.md](LAUNCHER.md)
for the browser and its limits.

[Explorer](../src/explorer.c) opens its display and keypad, then drops to
UID 1004 and the DATA group before opening the volume. [Editing](../src/editor.c)
uses an exclusive temporary sibling and a checked rename. [Terminal](../src/homebrew.c)
uses the existing SDL supervisor, with no audio grants. Its shell runs
as UID/GID 1002 on a devpts slave. Neither program is part of the launcher.
The terminal command is a SYSTEM app profile; DATA settings may change
arguments or the working directory but never the target or privilege level.

[Games](../src/games.c) is part of Flip Launcher, not a mode of Explorer.
Its background worker rebuilds the ROM index; saved profiles live separately
on DATA. At launch, Flip replaces itself with the shared
[`flip-helper`](../src/homebrew.c). The helper holds the USB lock, drops the
game child to UID 1002 with the DATA group, and restores device access and
console state before replacing itself with Flip Launcher at the same ROM.
[`flip-game`](../rootfs/etc/flip-game) only adapts the launch to RetroArch.

## Boot splash and power

The build generates the splash with [splash.py](../scripts/splash.py).
The inherited bootloader reads a 320×240, 8-bit BMP at `miyoo-splash.bmp`
on BOOT. The filename is inherited; no proprietary BIOS data or extra wait
is needed.

The graphical framebuffer menu has a recovery text path. Use the
[user shutdown instructions](GETTING-STARTED.md#shut-down-and-remove-the-card)
before removing the card. Dev2 first verified Restart and Shut down on the
original V90; dev3 added the framebuffer menu. Older dev3–dev13 builds used
a fixed prompt rather than the current completion signal.

## Tests and hardware checks

See [Testing](TESTING.md) for host and ARM checks, measured results, and
the difference between VM evidence and physical V90 behavior.
