# Flip launcher

Flip ships two separate binaries: the home screen and the built-in tools.
Boot goes to Home by default. [Auto-start last played game](GETTING-STARTED.md#start-with-your-last-game)
uses only the first entry in `DATA/.flip-recent-v1`. The game supervisor
updates that list only after a normal exit with observed framebuffer access.
Flip first restores the devices and clock and releases the temporary filesystem.
A crash or cleanup failure leaves the previous game intact. Only the first launcher
invocation from `flip-home` receives `--boot`. Recovery still opens the built-in
tools if the launcher is missing or fails.

- **Up/Down** moves one row at a time. At the edge, the list scrolls
  while labels keep their normal size. This works on Home, in game lists,
  Apps, Settings, Theme, Explorer and the Music library.
- On Home, **A** opens the selected row and **B** returns.
  Recently Played appears when available. Consoles with games appear above Apps
  and Settings. On an empty card, go straight to **Apps → Music**.
- Press **X** on a console to change its defaults or on a game to change only
  that game. **Start** saves and **B** cancels. **Y** rescans inside a game list.
- **Start** opens the shutdown confirmation from the launcher. **Cancel**
  is selected first; **B** also takes you back without shutting down.
- On Home and in the built-in tools, the **center button** turns only the
  backlight off or restores its previous level. Presses made while the screen
  is off aren't passed to the menu. Settings → Brightness adjusts in 5% steps. Hold Left or Right to repeat.
  Press **B** to save the final level once. Blanking the screen leaves it unchanged.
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


## Saved settings

After mounting DATA, Flip restores brightness and software volume before
Home or Boot to Game. The launcher reads up to 2 KiB of plain text from
`DATA/.flip-launch-config`. Each setting has its own default.

```ini
brightness=10
volume=50
theme=mono
autostart=0
```

Brightness uses backlight steps 1–20 on the original V90. An invalid or
missing value leaves the boot brightness alone unless the light is off,
in which case Flip restores half brightness. Volume accepts 0–100 in steps
of five. Unknown keys survive edits. Flip refuses to overwrite a file
larger than 2 KiB or containing NUL bytes.

On upgrade, Flip reads `.flip-volume-percent`, `.flip-theme` and the
`.flip-autostart` marker until the first Settings save. It imports the
other values under the USB lock and removes the old files only after
syncing the replacement. Any existing launch config takes precedence,
even if empty. To reset, empty it. Back up the old files before upgrading
if you plan to downgrade. Older firmware needs those files restored or
the settings selected again. Music keeps its own button map because its
unprivileged player edits and validates the whole map separately.

## Theme

Open **Settings → Theme**. **Up/Down** previews a palette immediately,
**Left/Right** jumps a page, **A** applies it and **B** cancels. Mono is
the default. Choose **Flip Original** for the green palette.

Flip saves the palette ID as `theme` in [Saved settings](#saved-settings).
Home, games lists, Apps, Music, Explorer and system menus use the same palette.
The welcome screen uses Mono before DATA is available. Missing or unknown IDs
also select Mono. Terminal and external apps draw their own screens.

## Apps

Music, [Explorer and Terminal](GETTING-STARTED.md#4-explorer-and-editor) are built in.
You can also add trusted POSIX shell shortcuts, folders and compatible IPKs.
In **Apps**, use **Up/Down** to browse and **Left/Right** to jump a page.
**L1/R1** jump to the first app in the previous/next group, wrapping at
the ends. Groups follow the displayed title initial, ignoring case and
grouping consecutive digits. Favorites and built-in Music stay separate.
**A** runs the selected app, **B** goes back, and **X** shows installation help.
**Y** refreshes without leaving the list after you finish transferring files.

Press **Select** for **Help**, to pin an app as a **Favorite**, or to revisit
**Last Output** for the most recent run. Favorites appear first; Flip remembers
your selection by filename in `DATA/Apps/.flip-apps`, but still boots to Home.
In Help and Last Output, **Up/Down** scroll through long text. Help opens
at the beginning and output at the last visible lines of the captured log.
**Settings → Help** has a quick guide to controls and moving files.

### Add an app

1. Shut down Flip, wait for the display to go dark and switch the V90 off.
   Use a card reader to open **DATA → Apps** on your computer.
   Or use **USB Tools → File Transfer** and open **DATA → Apps** in an MTP client.
2. Copy an original supported `.ipk` as downloaded, a single `.sh` file (try [Hello-Flip.sh](examples/Hello-Flip.sh))
   or an entire folder that contains `launch.sh` (try
   [Hello Folder](examples/Hello%20Folder)). Extract ZIP files on your computer
   first. Don't add an extra folder around the app.
3. Eject the card, insert it into the V90 and power on. Open **Apps**
   and press **A** on the app.

No installer, second file, or executable bit is needed for a plain `.sh`.
Use a folder when the script needs other files:

```text
DATA/Apps/Hello Folder/
  launch.sh     # required, at the top level
  message.txt   # any private resources your app needs
  help.txt      # optional, read by Flip
```

Folder apps start in their folder; loose scripts start in **DATA/Apps**.
The menu lists up to 32 SD apps plus the three built-ins. To remove an app, delete its
package, script or folder from **Apps** on your computer.

### Editable launch profiles

Bundled apps work without any setup. Flip reads their executables and
launch modes from SYSTEM; the SD card only overrides approved settings.
In `DATA/Config/Apps/terminal.conf`, for example:

```ini
title=My Terminal
cwd=data
```

`cwd=base` (the default) starts Terminal in its temporary home; `data` and
`apps` start it in the corresponding DATA folder. Add one `arg=` line per
literal argument if needed. No quotes, shell evaluation or environment
injection is required or supported. Keep the existing patched terminal and
its non-root, console-only permissions. Remove an override to restore its
factory profile. Music and Explorer allow title and description overrides;
their privileged launch parameters are fixed.

New apps still go in `DATA/Apps` as a trusted script, folder with
`launch.sh` or compatible IPK. Create
`DATA/Config/Apps/SD/<exact filename or folder name>.conf` to configure the
entry, e.g. `Hello.sh.conf`. Scripts accept `cwd` and literal `arg` lines;
IPKs retain their own validated launch metadata and accept only display
overrides. Press Y to reload names in Apps. Invalid profiles fall back to
defaults, and DATA stays `noexec`. No profile can choose a privileged target,
set a loader environment or change who an app runs as.

For a folder named `DATA/Apps/My Reader`, put overrides in
`DATA/Config/Apps/SD/My Reader.conf`. Keep the original `launch.sh` and
its header comments in place.

```ini
title=Books
cwd=base
arg=two words
```

This passes one argument to the script. Use up to eight, one per line.
With `base`, folders start in their own directory and standalone scripts
start in Apps. Removing the profile and pressing **Y** restores the
original labels and launch defaults. A profile follows the exact entry
name, so rename its file too if you rename the app.

### MiyooCFW homebrew

Copy the original [GMU musl m1](https://github.com/Apaczer/gmu/releases/download/v0.10.2-rc1-m1/gmu-miyoo-m1_musl.ipk)
or [Pixel Reader musl](https://github.com/Apaczer/pixel-reader/releases/download/rev1.1/reader_musl.ipk)
to `DATA/Apps/`. Both were tested under ARM user-mode QEMU. The V90
runs the ARM program natively. Choose the filename in Apps and press **A**.
Put music in **Music**. If you use Pixel Reader, you can create **Books** on
DATA for text files and EPUBs; Flip does not create it automatically. In
GMU, dismiss the initial help with **A**. Press the center button to leave
either app.

### Remember settings between launches

By default the workspace disappears on exit. To opt in, create an empty
file at the top level of DATA for each original package you use. Disconnect
USB file transfer before launching. Exit normally with the center button.

| App | Enable with | Saved file | Data kept |
| --- | --- | --- | --- |
| GMU | `GMU.persist` | `.flip-gmu-v1` | Settings, current playlist and the 17 built-in playlist presets |
| Pixel Reader | `Reader.persist` | `.flip-reader-v1` | Settings, last book and folder, up to 64 book positions |

Remove the marker to disable saving and loading. Put it back to resume.
To reset one app, back up and remove only its saved file while the app
is closed. A damaged snapshot blocks restore until you disable persistence
or move it aside. Only run trusted packages. Apps can still read the card.

Flip checks the open IPK against the original SHA-256 before restoring
anything. Other versions keep temporary workspaces. The helper holds the
USB lock through exit. Only the helper writes DATA, which stays `noexec`.
The app keeps UID/GID 1002, the 8 MiB tmpfs and 640-inode limit.

Each snapshot holds up to 64 KiB of named text records plus a four-byte
checksum. Over-limit sessions, crashes and detected write failures before
rename leave the old file in place. Keep backups. The checksum cannot
detect an app producing incomplete but valid text. VFAT cannot guarantee
recovery from a power cut during a directory update. Shut down normally.

### Package requirements

Flip supports a subset of MiyooCFW Beta 2 packages. An ar IPK 2.0 must
contain a gzip tar payload under `mnt/` with explicit directories, regular
files and one GMenu2X shortcut. Limits are 8 MiB each for the package,
inflated tar and temporary filesystem, 512 entries and 12 path components.
No links or extended tar headers. The shortcut must name a dynamic ARM
soft-float musl executable in `/mnt/apps/` or `/mnt/games/`. Flip accepts
simple literal arguments. For a `.sh` target it can read a matching
`./name.bin` invocation from the script. It never runs that script or IPK
hooks. Shell syntax, selector substitutions, static binaries, uClibc and
direct physical memory access are unsupported.

Flip leaves DATA mounted noexec. A fresh workspace holds the extracted
files. The importer and app run as UID/GID 1002 with no supplementary groups
and no new privileges. Screen, keyboard, keypad and playback access lasts
for the session. If the app fails to open the framebuffer within 12 seconds
after launch, Flip stops it. A package requiring a missing library needs a
compatible build or runtime. Copying libraries next to the IPK has no effect.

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

- Check **DATA/Apps** and check the extension. Use `.ipk` or `.sh` for
  loose files. A ZIP must be extracted first. Return to Home and reopen Apps
  after changing the folder, or press **Y** to refresh.
- If an app fails, Flip shows its exit code or signal and a short tail of its
  output. Output is held in RAM only. Use POSIX `sh`, not Bash-only commands.
  The script itself is stdin, not an interactive console. Apps don't run as
  root and can't write to DATA. Use `/tmp` for temporary output.
- Flip runs only regular files you explicitly select. It does not interpret
  `root=true` or `debug=true` and does not run arbitrary binaries from the card.
  This is not a full sandbox: only run shortcuts you trust.

## Checks

From the same source revision, cross-build the binaries and run
`python3 tests/test_launcher.py qemu-arm -cpu arm926 /path/to/flip-launcher`.
It covers menu navigation, blank/wake input, image output and recovery entry
logic. Actual panel backlight, charging status, and SD boot require a V90.


## Privileged debugging

Shell shortcuts under DATA run as UID/GID 1000. Editable SD card
files cannot request root, including with `debug=true` or `root=true`.
Music drops to UID/GID 1001 before opening the media library; it aborts
if it cannot drop privileges. Use the explicitly enabled [USB serial
console](USB.md) for trusted root diagnostics.
