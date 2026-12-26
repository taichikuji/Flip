# Flip boot diagnostics

## First-boot checkpoints

Read the current boot log in RAM at `/run/flip-boot.log` and use `dmesg` for
kernel messages. Panel, swap, storage or USB errors can save a snapshot to
`FLIPBOOT.TXT` and `FLIPDMESG.TXT` on **BOOT**.
A successful boot leaves these files alone, so they may describe an older boot.
A hang before error handling or an unwritable BOOT can leave no report.
Setup failures that reach the retry screen also save `FLIPFAIL.TXT` and
`FLIPFAIL-DMESG.TXT`. The welcome marker remains persistent.

| Last DATA checkpoint (log prefix `FLIPDATA:`) | What completed |
| --- | --- |
| `probe start` | Checked the root device. The initial storage probe is next. |
| `probe new` | Found a fresh card. Flip checks the welcome marker. |
| `welcome enter` | About to start flip-menu on tty1. |
| `welcome frame 1 written` | The first framebuffer write returned. The menu now waits for input. This cannot confirm LCD scanout. |
| `welcome exit=0` | The final A press was accepted. A nonzero exit stops setup before partitioning. |
| `preparing data volume` | Preparation is about to begin. Keep power on. |
| `probe ready` | Existing DATA volume detected. Expect no welcome or formatting. |

On a spare freshly flashed card, check that all four pages are visible
and require a fresh A press. Do not advance blindly. After confirmation,
wait for **Safe to switch off now** before switching off. Boot again and
check that Home appears and files survive. A log entry alone is never a
safe removal signal.

## V90 display comparison

In the pinned kernel, [entering graphics
mode](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/tty/vt/vt_ioctl.c#L252-L278)
blanks the VT and [fbcon initialization](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/video/fbdev/core/fbcon.c#L1116-L1137)
gates its initial mode setup on KD_TEXT. The splash patch also changes
the initial VRAM contents. The device logs do not distinguish these effects.

Flip uses the stock panel initialization and delays KD_GRAPHICS
until the UI maps fb0. A brief transition after the U-Boot logo is expected.
For a panel-only comparison use `FLIP_PANEL_SPLASH=1` with `./build.sh`.
Verify the result on a physical V90.
