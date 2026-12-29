# Flip boot diagnostics

## Settings and power

Check `SETTINGS:` in `/run/flip-boot.log` for DATA availability, the requested
software volume and mixer readback. A verified level confirms the driver's
logical setting. Check the physical wheel separately. If Settings reports a
save failure, turn off USB file transfer and check [the settings file](LAUNCHER.md#saved-settings).

Shutdown allows 30 seconds each for USB teardown, DATA unmount and final
sync. A USB failure skips unmount. An error or timeout leaves the display
on with **SD cleanup not confirmed**. This gives no assurance that power
can be cut. A kernel I/O request can outlive the timeout or stall the
kernel's own shutdown. The hook reports the failed command and status on stderr.

## Boot to Game

After an unexpected return to Home, read `cat /run/flip-boot.log` in Terminal
during the same boot. Look for `AUTOSTART:` and the preceding `FLIPDATA:`
messages. The extra entry stays in RAM. Record it before restarting.

| What you see | Check |
| --- | --- |
| DATA, history or ROM | Check the mount and the first line of `DATA/.flip-recent-v1`. Restore the exact path or play another game manually. |
| waiting for DATA partition | The disk probe recognized existing DATA. Flip waits up to one second for P4 and its geometry files, then checks the exact start and size before mounting. |
| CANNOT READ GAMES.INI | Check access to `DATA/Config/Games.ini`. Boot skips the game instead of guessing its core. An absent optional file still permits defaults. |
| GAME SCRIPT DID NOT START | The child did not reach the game script. Check SYSTEM and the SD card. |
| launch | Check the selected core, BIOS pack and helper. |
| helper | Check the reported device, configuration, exit code or signal. A signal alone cannot identify memory exhaustion. |
| DID NOT OPEN DISPLAY | The supervisor saw no framebuffer descriptor at timeout. |
| DID NOT PRESENT VIDEO | The framebuffer was open but SDL had not confirmed two successful flips. |

Only automatic launches load [the SDL probe](../src/boot-video.c). It records
a single marker in the session tmpfs after two successful `SDL_Flip` calls
to allow for an initial clear. The supervisor polls at 100 ms intervals for
about 12 seconds from child creation, then waits without a gameplay deadline
once confirmed. A slow core, a different video backend or a stalled SD can
exceed this budget. A successful flip cannot confirm LCD output, playable
content or subsequent progress. A blocked kernel I/O request can delay cleanup.
[Hold B at power-on](GETTING-STARTED.md#start-with-your-last-game) to skip
the attempt and try the same title manually.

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
