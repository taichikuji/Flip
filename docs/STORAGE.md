# First boot: make room for files

**For a fresh flash to a spare or backed-up card. Flashing erases the selected
card.** On the first boot, Flip uses the free tail of that card for a separate
FAT32 volume named **DATA**. New images use **BOOT**, **SYSTEM**, **DATA** and **FLIPSWAP**.
Older cards keep their existing **FLIPBOOT**, **FLIPROOT** and **FLIPDATA**
labels; Flip does not rename or reformat them.
Keep the V90 on until Flip says **Safe to switch off now**. Then move the
physical power switch to **OFF**, then **ON**. Flip does not restart itself.

On a fresh flash, Flip shows a short English welcome with the controls
and a tour of Home. Press A to advance and A on the last card to start
setup. This saves an empty `.flip-welcomed` marker on the boot volume. If the
welcome screen or keypad fails before confirmation, setup stops before
partitioning. See [first-boot checkpoints](DIAGNOSTICS.md#first-boot-checkpoints).

Flip tries to register the new data partition with the running kernel, then
formats it and creates the folders before asking for the power cycle. It
unmounts DATA and syncs before showing **Safe to switch off now**. The next
boot can mount DATA and go straight to Home. If the running kernel cannot
confirm the new partition, Flip asks for the power cycle earlier and finishes
formatting on the next boot. Normal boots skip both the tutorial and setup
screens. USB and storage diagnostics stay in FLIPBOOT.TXT.

1. Shut down from Flip, then wait five seconds before moving the physical
   switch to OFF and removing the card.
2. On the Mac, open **DATA** (or **FLIPDATA** on an existing card), not the boot volume. Copy a small file into Music
   or ROMs, eject the card, and boot Flip again.
3. Shut down, put the card back in the Mac, and verify your file is still
   there. The read-only Linux system partition may prompt macOS to initialize
   it; choose **Ignore**. You can also reach the same volume via **USB Tools → File Transfer** with an MTP client.

New images ship with 256 MiB of dedicated microSD swap. **FLIPSWAP** is
partition 3, immediately after SYSTEM. DATA is partition 4 and occupies
the remaining space through the end of the card. Flip checks the partition table and the live device geometry
before activating swap. Missing or invalid swap is logged without blocking
boot. No swap file is created on DATA. Existing installations are not
repartitioned in place; back up DATA before flashing a new image. The swap
partition is a fallback for memory peaks, not part of the RAM budget for Flip
apps or ordinary GBA play.

The installer requires a recognized Flip partition table and at least 64 MiB
of unallocated space after swap. It refuses to modify unexpected layouts. The reserved
partition type distinguishes in-progress setup from a finalized volume;
after an interruption, a recognizable volume is mounted without formatting,
while ambiguous data is left untouched. If the data volume is missing, read
FLIPBOOT.TXT before reflashing. Nothing here changes the working A-to-C
serial path or enables low-battery shutdown.
