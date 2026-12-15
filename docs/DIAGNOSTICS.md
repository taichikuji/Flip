# Flip dev1 boot diagnostics

On the first original Powkiddy V90 hardware test, dev0 reached U-Boot's
`Starting kernel…` but showed no Flip text or USB serial port after a minute.
This does not say whether Linux stalled or Linux ran without visible output.

Dev1 keeps the same SPL, U-Boot, kernel, device tree and partition layout.
It no longer imports the generated uEnv.txt: the file captured on the V90
contained unexpected binary bytes intermixed with the expected settings. The
board arguments come from U-Boot’s in-memory environment. The build also
tries to write a startup checkpoint and kernel log to the FAT boot volume
before bringing up the screen, then updates them after the display and USB steps.
Whether the bad environment file caused the stall is unconfirmed. The Linux root remains read-only.

1. With the console off, flash the extracted `Flip-v90-dev1.img` to the same
   spare microSD using the [Etcher steps](BUILD.md#flash-with-balenaetcher). Use
   the dev1 image in place of dev0. Flashing erases the card.
2. Start the V90 and note the last thing on-screen after one minute. Check the
   Mac for a new serial port if convenient. If you have the USB shell, run
   `poweroff` there and wait for Linux to halt. Otherwise, switch OFF once the
   test has settled. Use the physical OFF switch before removing the card.
3. On the Mac, open the FAT volume named `FLIPBOOT` and look for these files:

   - `FLIPBOOT.TXT`: last startup checkpoint. If present, Linux mounted the
     root filesystem and ran Flip's startup code.
   - `FLIPDMESG.TXT`: Linux messages as of that checkpoint.
   - `uEnv.txt`: U-Boot's generated board settings, independent of Linux.

   Missing Flip logs mean only that no checkpoint was written; this can also
   happen if Linux could not mount or write the FAT volume.

Run `./build.sh` to build `Flip-v90-dev1.img` on Debian as in the
[build guide](BUILD.md#one-command-build). The diagnostic USB shell has root
access without a password; connect only to a trusted machine.
