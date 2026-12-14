# Flip architecture and source map

Start with [BUILD.md](BUILD.md) from a fresh clone. Everything written for Flip
lives in this repository; no previous SD image, developer checkout, or attached
V90 is required to build. The build downloads and verifies published upstream
binaries. Their corresponding source revisions and licenses are listed in
[UPSTREAM.md](UPSTREAM.md); Linux, U-Boot, and the other upstream projects are
not vendored or compiled by Flip's image builder.

## What runs today

| Area | Source | What to keep intact |
| --- | --- | --- |
| Image assembly | [build.sh](build.sh), [build.py](build.py) | Pinned inputs, ARM926 build, and the original SPL offset. The builder writes a new image file, never a disk. |
| Boot and splash | [boot.cmd](boot.cmd), [splash.py](splash.py), [flip-init](rootfs/etc/flip-init) | Reuse the matching musl-release boot chain. The boot script uses U-Boot’s in-memory V90 settings. The root stays read-only. |
| Built-in tools | [menu.c](menu.c), [screen.c](screen.c), [inittab](rootfs/etc/inittab) | BusyBox init runs the menu after storage setup; the menu reads ARM32 keypad events and renders through the framebuffer. |
| Data volume | [storage.c](storage.c), [flip-data](rootfs/etc/flip-data) | Only a verified Flip boot card may gain a third partition. Do not format an existing volume or execute files from FLIPDATA. |
| USB and audio | [flip-usb](rootfs/etc/flip-usb), [flip-audio](rootfs/etc/flip-audio), [flip-checkpoint](rootfs/etc/flip-checkpoint) | USB starts off. Serial is explicit trusted-host development access; MTP shares disposable RAM, not the SD card. Test Audio uses the pinned codec interface; no audio starts by itself. |

## Planned launcher boundary

The tools menu is the dev8 UI. The intended split is two independently built
executables: keep a small built-in tools/recovery menu with a short boot
selection window, then hand off to a replaceable Flip Launcher executable.
Keep hardware, power, and storage in the base. Missing or broken launchers
must fall back to built-in tools. Both executables may share rendering code
without requiring a new base build to replace the launcher. SimpleMenu or
GMenu2X can validate compatibility later; neither is a required base component.

## Tests and hardware checks

- [test_menu.py](test_menu.py) feeds ARM32 input events and checks framebuffer
  previews. Run with the ARM menu binary and QEMU user-mode ARM926 emulation.
- [test_usb.py](test_usb.py) runs the mode switcher against fake sysfs, mounts
  and gadget processes. A passing test does not imply a host saw the real V90.
- [test_storage.py](test_storage.py) uses the real ARM allocator and FAT formatter
  against disposable sparse image files, including repeated setup and invalid
  layouts. Never pass an actual SD device as the fixture.
- [USB.md](USB.md), [AUDIO.md](AUDIO.md), and [STORAGE.md](STORAGE.md) give the
  physical test steps. Dev7 serial worked on the original V90 over USB-A to
  USB-C. First-boot FLIPDATA still needs physical testing as of dev8 release.

For performance changes, measure before and after on the same V90: boot time,
idle memory/CPU, and battery drain during screen-off playback. Avoid adding
resident services solely to make the launcher replaceable.
