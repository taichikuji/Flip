# V90 launcher list UI verification

Performance baseline: `d97a096c23754b71fcac2d70c41ee867f5aa0ce3`, before the English/optimization correction.

The PNGs are native 320×240 output from the production C renderer (`--frame home`,
`games-list`, `games-options`), without resizing. ARM926 and host PPMs match byte for byte.
The sample catalog uses titles only; no ROM artwork, MinUI assets or code is included.
The compiled bitmap font is DejaVu Sans Bold, with its license in `licenses/DejaVu.txt`;
Pillow and TTF files are used only by the optional authoring script, never on the V90.

## Checks executed

- Host: `tests/test_launcher.py`, `tests/test_games_catalog.c`, `tests/test_games.py`,
  `tests/test_ui.c`, and `tests/test_launcher_exec.py`. Built with `-Wall -Wextra -Werror`.
- ARM926: production static launcher and catalog tests built with Zig 0.15.2,
  `-target arm-linux-musleabi -mcpu=arm926ej_s -Os`; executed with QEMU `-cpu arm926`.
  The full preview/navigation tests and all catalog/history tests passed.
- Exec/return: console and Recently Played, each with normal exit, exit code 7 and SIGSEGV.
  The actual launcher and actual helper use the same PID through exec; the child
  verifies its parent is the helper. The same ROM and source list return, with an
  appropriate error notice. These tests use simulated devices and a tiny process,
  not RetroArch. In the ARM exec smoke the launcher is ARM and the helper is host.
- History: maximum 12 paths, launch order/deduplication after reopening, missing ROM
  omission even with a stale catalog, hidden empty history, and absent DATA without
  writing history elsewhere. The existing catalog remains the only ROM index.
- Input: vertical lists, bounded movement, B return, dropped/repeated events,
  screen blank/wake (not suspension), and existing Apps entry/return.
- Existing adapter tests verify the central RetroArch toggle binding, game keys,
  stable saves and isolated overrides. Emulation config, cores and helper production
  code are unchanged.

## Host RAM comparison

Seven runs each, same cached catalogs (four folder components), same RGB565 framebuffer
fixture and production renderer. The existing scanner is locked out in both versions.
Numbers are median KiB from `/proc/PID/smaps_rollup`, for the launcher waiting on Home.
They are host measurements, not V90 RAM. Raw runs and hashes: `minui-memory.json`.

| ROM paths | RSS before → after | Anonymous PSS before → after |
| --- | --- | --- |
| 0 | 1180 → 1168 | 460 → 460 |
| 256 | 1232 → 1220 | 484 → 484 |
| 4096 | 1628 → 1616 | 880 → 880 |

In each version, 10.5 seconds of idle time produced zero additional frames and zero
CPU ticks. Both poll observations recorded one rendered frame and a 10,000 ms timeout.

## English labels and rendering optimization

- Home, ROM options, warnings and footer hints use English. Titles and catalog IDs
  are unchanged. Git author/committer identity is the verified account's existing
  `Iván Pérez <48720361+taichikuji@users.noreply.github.com>`.
- ASCII glyph lookup is direct; text clipping measures once, then draws in one pass.
- Bitmap rows are packed into bytes, with empty trailing rows omitted. All glyph
  pixels, including supported accented ROM titles and fallback characters, retain
  the exact previous checksum: `4a4f80df7e264b03`.
- Home reads its existing catalog once per render; return to Recently Played
  reuses its loaded journal instead of reading it a second time.
- The active-drawing benchmark in `tests/test_ui.c --bench` renders 200 frames
  with six long titles. Five runs, median CPU milliseconds:

| Renderer benchmark | Before | After |
| --- | --- | --- |
| Linux host | 111.641 | 16.292 |
| ARM926 in QEMU | 456.965 | 115.514 |

These are simulated active-rendering measurements, not V90 timings. The static
ARM launcher shrank from 160,188 to 147,412 bytes. No dependency, animation or
idle redraw was added. Raw benchmark samples are in `minui-memory.json`.

## Physical V90 still required

Check LCD legibility/contrast, keypad mapping and feel, battery/charging readings,
DATA/SD write persistence, actual device RAM and framebuffer/input recovery after
RetroArch exits or fails. Verify the central button opens RetroArch and its existing
Continue, Save, Load, Options and Close Content actions remain usable with real cores.
No device image, dev25 assets, kernel, boot, partition, swap or release was changed;
no development release was published.
