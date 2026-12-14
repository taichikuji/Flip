# Flip dev8: the SD card's remaining space

**For a fresh flash to a spare or backed-up card. Flashing erases the selected
card.** On the first boot, dev8 uses the free tail of that card for a separate
FAT32 volume named **FLIPDATA**. It does not grow the boot or system partitions.
Expect one automatic restart; don't cut power during first setup. The normal
Flip menu should return when the second boot finishes.

On a fresh flash, Flip shows a short English welcome with the controls
and a tour of Home. Press A to advance and A on the last card to start
setup. This saves an empty `.flip-welcomed` marker on FLIPBOOT.

Flip tries to register only the new data partition with the running kernel,
then formats it and creates the folders before restarting once. The next boot
can mount FLIPDATA and go straight to Home. If the running kernel won't expose
or confirm the new partition, Flip takes the older safe path: restart once,
then finish formatting before opening Home. Keep the V90 on until Home
appears. Normal boots skip both the tutorial and setup screens. USB and
storage diagnostics stay in FLIPBOOT.TXT.

1. Shut down from Flip, then wait five seconds before moving the physical
   switch to OFF and removing the card.
2. On the Mac, open **FLIPDATA**, not **FLIPBOOT**. Copy a small file into Music
   or ROMs, eject the card, and boot Flip again.
3. Shut down, put the card back in the Mac, and verify your file is still
   there. The read-only Linux system partition may prompt macOS to initialize
   it; choose **Ignore**. FLIPDATA is independent of USB File Transfer, which
   still uses a small temporary RAM volume.

The installer requires a recognized dev8 partition table and at least 64 MiB
of unallocated space. It refuses to modify unexpected layouts. The reserved
partition type distinguishes in-progress setup from a finalized volume;
after an interruption, a recognizable volume is mounted without formatting,
while ambiguous data is left untouched. If FLIPDATA is missing, read
FLIPBOOT.TXT before reflashing. Nothing here changes the working A-to-C
serial path or enables low-battery shutdown.
