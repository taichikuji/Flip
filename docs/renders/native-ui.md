# Flip Launcher on the original V90

![Nine native 320×240 frames from Home, Settings, Apps, Explorer, the editor, Music and the theme picker](native-ui.png)

## What fits Flip

MinUI's [main loop](https://github.com/shauninman/MinUI/blob/dbf89435a5179788418ff3573042cf9c7e75d9e0/workspace/all/minui/minui.c#L1582-L1676)
makes the selection clear and redraws only when needed. Its
[button groups](https://github.com/shauninman/MinUI/blob/dbf89435a5179788418ff3573042cf9c7e75d9e0/workspace/all/common/api.c#L790-L839)
reserve space for actual label widths. Flip already had a list and a bitmap font
on Home. Native tools now share the selection shape, font, battery and button
hints. Secondary actions sit above the footer so Select fits in Apps.
The editor keeps fixed-width text for cursor alignment.

We removed the unused tile renderer and duplicate list drawing. Music keeps its
cassette, album navigation and screen-off controls. A game resume shortcut or
automatic sleep would need separate decisions about playback and the power
switch. Neither belongs in a visual change. Terminal and external apps own
their displays. No MinUI code, fonts, art or runtime dependencies were imported.

## Checks against 7a11ba2

Run `./tests/host.sh` and `python3 tests/bench_home.py --report /tmp/home.json`.
Both passed. The simulated waiting Home drew once per run. All 29 palettes
passed four RGB565 contrast checks each, with a minimum ratio of 6.50 to 1.
AddressSanitizer and UndefinedBehaviorSanitizer passed for test_ui and test_title.

Zig 0.15.2 built Launcher, system tools, Explorer and Music. ARM926 user-mode
QEMU passed menu, launcher, title and launch/return tests including child
failure and signal exit. The host and emulated launcher produced identical
PPMs for 33 fixtures. Reproduce the gallery with `--frame NAME out.ppm` using
home, settings, apps-list, explorer, editor, music-library, music-playing,
music-mapping and theme-flip in order.

Run in Bash at each revision with separate output paths.

```bash
cc=(zig cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os -static -s)
"${cc[@]}" -Wall -Wextra -Werror src/{launcher,games,apps,app-profile,screen,theme,battery,keypad}.c -o launcher
"${cc[@]}" -Isrc tests/test_ui.c src/{theme,battery}.c -o bench-ui
wc -c launcher
size launcher
qemu-arm -cpu arm926 ./bench-ui --bench
```

| Measurement | 7a11ba2 | e99f205 |
| --- | ---: | ---: |
| Stripped launcher bytes | 147412 | 141732 |
| BSS bytes | 88664 | 88664 |
| CPU ms per 200 long-title option frames, median | 146.472 | 53.816 |

Five alternating runs measured process CPU time under QEMU, excluding display
transfer. Baseline samples were 149.323, 144.646, 138.377, 146.472 and 163.042 ms.
New samples were 55.634, 53.816, 51.700, 53.332 and 62.976 ms.
BSS alone cannot establish total RAM use. No SD image or physical test was run.

## On the V90

1. On a spare card check first boot, the A prompt and safe shutdown in daylight.
2. Check Home with and without history. Press X on a console, cancel with B,
   then save with Start. Check the same row stays selected and game overrides survive.
3. Switch between Mono and Flip Original, restart and inspect Apps, long names
   in Explorer, editor cursor visibility and the USB menu on the LCD.
4. Play a long accented title, toggle the screen off and back on, check audio
   continuity and return to Apps. Check battery indication and keypad repeat.
