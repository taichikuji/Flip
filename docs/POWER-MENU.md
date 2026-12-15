# Flip dev3: graphical power menu

On the original V90, dev2 booted from a 16 GB microSD and its buttons, Restart
and Shut down worked. Dev3 keeps that input and power logic and adds a 320×240
framebuffer menu with highlighted rows. If the framebuffer cannot be opened,
it falls back to the text menu. Dev3 uses the complete matching bootloader,
kernel, device tree and module set from the latest tagged official MiyooCFW
musl image: [2.0.0 Beta 2](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2).
The original MiyooCFW system and applications are not copied.

1. Unzip the dev3 release asset, verify the SHA-256, and flash the extracted
   .img to a spare microSD using the [Etcher steps](BUILD.md#flash-with-balenaetcher).
   Flashing erases the selected card. Keep dev2 as the known-good fallback.
2. With the V90 switch OFF, insert the card. Slide the switch ON. You should
   see a cream and green **FLIP DEV3** screen with **Restart** and **Shut down**.
3. Use the D-pad up/down to move and **A** to select. Both actions default to
   **Cancel**. Use **B** to go back without restarting.
4. To test **Restart**, select it, move to **Confirm**, and press **A**.
   Flip should return to the menu without touching the physical switch.
5. On builds with the shutdown completion signal, select **Shut down** and
   confirm. Wait for the screen to go dark (or say **Safe to switch off**),
   then move the physical switch to **OFF**. Flip shows this only after
   FLIPDATA is unmounted and disk writes are synced. If it reports that
   FLIPDATA was not unmounted, don't treat that as a safe-to-remove signal.
   On dev3 through dev13 the old menu used a fixed five-second prompt.

If the graphical menu does not appear, tell us the last thing on the screen
(graphics, text menu, or bootloader). The FAT boot volume may contain
`FLIPBOOT.TXT` and `FLIPDMESG.TXT` for diagnosing boot.

The development USB shell has root access without a password; connect only to
trusted hosts. USB enumeration on the Mac was not confirmed in dev1.
Dev3 does not add audio, emulators or a data partition.

## Development

The build script fetches a SHA-256-pinned Zig toolchain and compiles the small C
menu as a static ARMv5 executable. It cleans its temporary compiler files and
caches by default. Offline, replay ARM32 inputs and verify rendered pixels:

```sh
python3 tests/test_menu.py qemu-arm -cpu arm926 ./flip-menu
qemu-arm -cpu arm926 ./flip-menu --frame restart restart.ppm
```

As a follow-up, reserve a separate Mac-readable data partition for music and
test files. The read-only system remains separate; adding music should not
replace the firmware image.
