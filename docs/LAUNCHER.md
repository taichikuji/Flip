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
  is off aren't passed to the menu. Settings → Display has 20% steps; this is not suspend.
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

## Add a script

After the first boot sets up the card, copy a trusted POSIX shell script
to `FLIPDATA/Apps` using Finder. Use a short name (letters, digits, hyphens
or underscores, ending in `.sh`), and Unix line endings. There is no
install step. Open Apps, find the script with **Left/Right**, and press
**A** to run it. After the script exits, Flip returns to the same entry.

A minimal `hello.sh`:

```sh
printf 'Hello from Flip\n' > /tmp/flip-hello.txt
```

This first version lists up to 32 regular scripts. It does not import
GMenu2X manifests, support tile icons per app, or run arbitrary binaries
from the data volume. Scripts start explicitly, with a restricted environment
and an unprivileged user (UID/GID 1000); FLIPDATA stays mounted noexec.
This is not a full sandbox: only run scripts you trust.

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
