# Flip dev2: first on-device menu

Dev2 keeps the bootloader, kernel, board profile and partition layout that
booted on the original V90 with a 16 GB microSD. It adds a small power menu.
It does not add audio, emulators, new USB behavior or a data partition.

1. Unzip the dev2 release asset, check its SHA-256, and flash the extracted
   .img to a spare microSD using the [Etcher steps](BUILD.md#flash-with-balenaetcher).
   Flashing erases the selected card.
2. With the V90 switch OFF, insert the card. Slide the switch ON. The screen
   should show **FLIP dev2** and the **Power menu**.
3. Use the D-pad up/down to move and **A** to select. Both actions default to
   **Cancel**. Use **B** to go back without restarting.
4. To test **Restart**, select it, move to **Confirm**, and press **A**.
   Flip should return to the menu without touching the physical switch.
5. To test **Shut down**, select it and confirm. When the shutdown message
   appears, give Linux at least five seconds to finish, then move the physical
   switch to **OFF**. Switch **ON** to boot again. The screen may keep the last
   frame after Linux halts; this build cannot turn the physical switch off.

The inherited diagnostic USB shell has root access without a password; connect
only to trusted hosts. USB enumeration on the Mac was not confirmed in dev1.
The dev2 menu and power actions still need testing on actual hardware.

## Development

The build script fetches a SHA-256-pinned Zig 0.15.2 toolchain and builds the
small C menu as a static ARMv5 executable. It cleans its temporary compiler
files and caches by default. The other build inputs remain the same.

For a built menu binary, replay recorded-shaped input events under ARM926
user-mode emulation without issuing reboot or shutdown:

```sh
python3 test_menu.py qemu-arm -cpu arm926 ./flip-menu
```

As a follow-up, reserve a separate Mac-readable data partition for music and
test files. The read-only system remains separate; adding music should not
replace the firmware image.
