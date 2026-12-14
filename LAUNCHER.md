# Flip dev9 launcher (development)

Flip ships two separate binaries: the home screen and the built-in tools.
Normal boot goes directly to Home. If the launcher is missing or fails,
Flip starts the built-in tools automatically. The next boot attempts Home again.

- **Left/Right** highlights the Settings, Display, or Apps tile; **A** opens it.
  Use **B** to return. Settings contains the USB and power tools.
- On Home and in the built-in tools, the **center button** turns only the
  backlight off or restores its previous level. Presses made while the screen
  is off aren't passed to the menu. Display has 20% steps; this is not suspend.
  The shortcut does not take over while a third-party app owns input.
- The battery icon is a rough voltage-based estimate. It ignores isolated spikes and changes by at most five points per 10-second update. A charging mark is only
  shown for an explicit driver report. The pin used by the bundled driver is
  documented for another board, so charging status may remain unavailable
  on the original V90. There is no low-battery shutdown yet.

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
`python3 test_launcher.py qemu-arm -cpu arm926 /path/to/flip-launcher`.
It covers menu navigation, blank/wake input, image output and recovery entry
logic. Actual panel backlight, charging status, and SD boot require a V90.
