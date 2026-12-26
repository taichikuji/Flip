# First boot: make room for files

**For a fresh flash to a spare or backed-up card. Flashing erases the selected
card.** On the first boot, Flip uses the free tail of that card for a separate
FAT32 volume named **DATA**. New images use **BOOT**, **SYSTEM**, **SWAP** and **DATA**.
Older cards keep their existing **FLIPBOOT**, **FLIPROOT**, **FLIPSWAP** and **FLIPDATA**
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
screens. Routine diagnostics stay in RAM. See [failure reports](DIAGNOSTICS.md#first-boot-checkpoints).

1. Shut down from Flip, then wait five seconds before moving the physical
   switch to OFF and removing the card.
2. On the Mac, open **DATA** (or **FLIPDATA** on an existing card), not the boot volume. Copy a small file into Music
   or ROMs, eject the card, and boot Flip again.
3. Shut down, put the card back in the Mac, and verify your file is still
   there. The read-only Linux system partition may prompt macOS to initialize
   it; choose **Ignore**. You can also reach the same volume via **USB Tools → File Transfer** with an MTP client.

Flip reserves 256 MiB of dedicated microSD swap on the card. **SWAP** (legacy **FLIPSWAP**) is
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
while ambiguous data is left untouched. Before preparing or formatting an
empty entry, Flip verifies the first 4 KiB of the proposed DATA partition
(including the usual FAT32 backup boot sector) are zero. This is a guard
against stale headers, not a scan of all unallocated space. On a reused
card it can deliberately stop setup. If DATA is missing, check FLIPBOOT.TXT
and preserve or back up any existing data before erasing the card. Nothing here changes the working A-to-C
serial path or enables low-battery shutdown.

## Compact clean install

By default the image ends immediately after SYSTEM. The MBR reserves P3
at its final size, so the card needs room for swap and at least 64 MiB
of DATA beyond the image. On a card with that
exact layout and no P4, the compact first-boot welcome asks you to confirm a
clean install. Only after confirmation does Flip initialize the swap header
and clear the first 4 KiB of the future DATA extent. It flushes both writes
before marking the layout initialized. The regular DATA setup then runs, with
its existing checks. A power cut before the layout is committed leaves the
card eligible for the same confirmation on retry; an existing P4 is never
eligible for the compact initialization step.

After the power cycle, check `/proc/swaps` over USB serial for
`/dev/mmcblk0p3` and verify that DATA is mounted. The early swap check
can log “not enabled” before confirmation. Setup retries activation after
initializing P3. A normal boot never repeats this initialization.

## Full and older images

Full images built with `FLIP_COMPACT=0` include 4 KiB of zeros after swap. Flashing the full
image overwrites that span, including any old FAT32 backup boot sector at
the proposed DATA start. Partition offsets and the installer check are
unchanged. Back up the entire old card first: this is not an in-place update.

Some older images (including dev24) end at swap. A normal flash only overwrites
the image length, so they can leave stale DATA header bytes on reused cards.
Flip refuses to format if those bytes are nonzero, shows **DATA NOT MOUNTED**
on Home and records the refusal in `FLIPBOOT.TXT`.

Use a fresh card, or **back up the entire old card first**. For a deliberate
clean install to a backed-up card, append 4 KiB of zeros to a **copy of the
uncompressed, unmodified Flip image** before flashing. This makes the flash
overwrite those bytes too. This is not a migration or recovery procedure:
it can destroy the old DATA volume's primary and backup boot sectors.
Do not use it to recover missing files, or on an image of an installed card.

In a terminal on Linux or macOS, with the original `.img` in the current
directory (adjust the input name to match):

```sh
img=Flip-v90-dev.img
out=Flip-v90-clean-install.img
# Accept only the standard 128 MiB or 320 MiB SYSTEM image lengths.
test ! -e "$out" && case "$(wc -c < "$img" | tr -d '[:space:]')" in
    412090368|613416960)
        (set -C; cat "$img" > "$out" && dd if=/dev/zero bs=4096 count=1 >> "$out")
        ;;
    *) echo "Unexpected image size; nothing written." >&2; false ;;
esac
```

Flash the resulting file to the backed-up card, selecting the correct target.
For the standard images, the added bytes start at LBA 804864 (128 MiB SYSTEM)
or LBA 1198080 (320 MiB SYSTEM), with 512-byte sectors. Partition entries,
including the start of DATA, do not move.
