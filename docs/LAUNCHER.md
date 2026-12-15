# Flip launcher (development)

Flip ships two separate binaries: the home screen and the built-in tools.
Normal boot goes directly to Home. If the launcher is missing or fails,
Flip starts the built-in tools automatically. The next boot attempts Home again.

- **Left/Right** highlights the Settings, Apps, or Games tile; **A** opens it.
  Use **B** to return. Settings contains the USB and power tools.
- **Start** opens the shutdown confirmation from the launcher. **Cancel**
  is selected first; **B** also takes you back without shutting down.
- On Home and in the built-in tools, the **center button** turns only the
  backlight off or restores its previous level. Presses made while the screen
  is off aren't passed to the menu. Settings → Brightness adjusts in 5% steps. Hold Left or Right to repeat.
  The shortcut does not take over while a third-party app owns input.
- The battery has **five bars**, not a percentage. Flip uses
  [MiyooCFW's voltage bands](https://github.com/MiyooCFW/gmenu2x/blob/master/src/platform/miyoo.h)
  with strict cutoffs at 3520, 3700, 3800, 3900 and 4100 mV. A median of
  three polls filters isolated spikes. Empty shows a low-battery mark;
  missing or implausible voltage shows a question mark. The charging
  mark only appears if the driver reports charging, which may be
  unavailable on the original V90. Read raw mV with
  `cat /sys/class/power_supply/miyoo-battery/voltage_now` over USB serial.
  No low-battery automatic shutdown is enabled.


## Theme

Open **Settings → Theme**. **Up/Down** previews a palette immediately,
**Left/Right** jumps a page, **A** applies it and **B** cancels. Flip Original
is the default; the other 27 palettes are Flip takes on the supplied swatches,
adjusted for the handheld display.

A selection is saved as a theme ID in `FLIPDATA/.flip-theme` and applies
to Home, Display, Apps, Settings, USB, and power screens. Missing or
unrecognized settings use Flip Original. The first-boot welcome still uses
Flip Original before FLIPDATA is available. Flashing erases the card.

## Apps

Flip Music is built in. Other apps can be **trusted POSIX shell shortcuts**.
In **Apps**, use **Up/Down** to browse and **Left/Right** to jump a page.
**L1/R1** jump to the first app in the previous/next group, wrapping at
the ends. Groups follow the displayed title initial, ignoring case and
grouping consecutive digits. Favorites and built-in Music stay separate.
**A** runs the selected app, **B** goes back, and **X** shows installation help.
**Y** refreshes without leaving the list after you finish transferring files.

Press **Select** for **Help**, to pin an app as a **Favorite**, or to revisit
**Last Output** for the most recent run. Favorites appear first; Flip remembers
your selection by filename in `FLIPDATA/Apps/.flip-apps`, but still boots to Home.
In Help and Last Output, **Up/Down** scroll through long text. Help opens
at the beginning and output at the last visible lines of the captured log.
**Settings → Help** has a quick guide to controls and moving files.

### Add an app

1. Shut down Flip, wait for the display to go dark and switch the V90 off.
   Use a card reader to open **FLIPDATA → Apps** on your computer.
   **USB tools → Temporary files** only shares a RAM disk.
2. Copy either a single `.sh` file (try [Hello-Flip.sh](examples/Hello-Flip.sh))
   or an entire folder that contains `launch.sh` (try
   [Hello Folder](examples/Hello%20Folder)). Extract ZIP files on your computer
   first. Don't add an extra folder around the app.
3. Eject the card, insert it into the V90 and power on. Open **Apps**
   and press **A** on the app.

No installer, second file, or executable bit is needed for a plain `.sh`.
Use a folder when the script needs other files:

```text
FLIPDATA/Apps/Hello Folder/
  launch.sh     # required, at the top level
  message.txt   # any private resources your app needs
  help.txt      # optional, read by Flip
```

Folder apps start in their folder; loose scripts start in **FLIPDATA/Apps**.
The menu lists up to 32 SD apps plus Music. To remove an app, delete its
script or folder from **Apps** on your computer.

### Name your app and give it an icon

Optional comments at the top of the script, before its first command, set the
title, one-line description and icon. Use an ordinary text editor and Unix (LF)
line endings. The display is small, so keep labels short and use basic Latin
characters for them.

```sh
#!/bin/sh
# flip-title: Hello Flip
# flip-description: Your first shortcut
# flip-icon: terminal

printf '\nHello from Flip!\n'
```

The icon can be `terminal` (the default), `music` or `tool`. Flip reads these
as display labels, not as commands; unknown comments do nothing. Add a short
`help.txt` inside a folder app, or put `Hello-Flip.txt` next to a loose
`Hello-Flip.sh`. With no help file, Flip shows the one-line description.

### If the app doesn't show or run

- Check **FLIPDATA/Apps** and make sure the real extension is `.sh`, not
  `.sh.txt`. A ZIP must be extracted first. Return to Home and reopen Apps
  after changing the folder, or press **Y** to refresh.
- If an app fails, Flip shows its exit code or signal and a short tail of its
  output. Output is held in RAM only. Use POSIX `sh`, not Bash-only commands.
  The script itself is stdin, not an interactive console. Apps don't run as
  root and can't write to FLIPDATA. Use `/tmp` for temporary output.
- Flip runs only regular files you explicitly select. It does not interpret
  `root=true` or `debug=true` and does not run arbitrary binaries from the card.
  This is not a full sandbox: only run shortcuts you trust.

## Checks

From the same source revision, cross-build the binaries and run
`python3 tests/test_launcher.py qemu-arm -cpu arm926 /path/to/flip-launcher`.
It covers menu navigation, blank/wake input, image output and recovery entry
logic. Actual panel backlight, charging status, and SD boot require a V90.


## Privileged debugging

Shortcuts under FLIPDATA always run as UID/GID 1000. Editable SD card
files cannot request root, including with `debug=true` or `root=true`.
Music drops to UID/GID 1001 before opening the media library; it aborts
if it cannot drop privileges. Use the explicitly enabled [USB serial
console](USB.md) for trusted root diagnostics.
