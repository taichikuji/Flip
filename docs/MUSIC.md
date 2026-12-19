# Flip Music and audio

Flip Music uses [mpg123] for MP3 decoding and ALSA for output. [Apaczer's Miyoo port of GMU] uses mpg123 too and
is a reference for playback, playlist handling, power and keypad
behavior. Its playback core depends on SDL even without the SDL
frontend; we are not importing that dependency for the MP3-only app.

## Shoulder buttons

| Button | Tap | Hold |
| --- | --- | --- |
| L1 | Previous track | Seek back in 5-second steps |
| R1 | Next track | Seek forward in 5-second steps |
| L2 | Toggle shuffle | Previous album |
| R2 | Pause/resume | No action |

Hold wins over tap. Only seek actions repeat, and releasing a hold
never triggers the tap. The mapper allows any listed action or None in
each slot. Previously saved mappings are preserved. The editor uses the D-pad and A to change a selection; X
restores defaults to the current draft. B saves changes atomically
to DATA on the way back. An unchanged map isn't written. If saving
fails, B retries, and Start goes back without applying the draft.

## Use

1. After DATA is set up, put MP3s under `Music/`. Albums are folders
   directly inside Music, with tracks sorted by filename (use 01, 02, etc.).
   The first version scans up to 256 tracks and 64 album slots.
2. Open **Apps → Music**. Use **Up/Down** for tracks. **Left/Right**
   selects the first track in the previous or next nonempty album, wrapping
   at the ends. The selected folder appears under the list. **Music** means
   files directly in Music. Press **A** to play or pause. During playback
   **Left/Right** still changes tracks.
   B during playback stops the track and returns to the library.
3. **Start** in the library opens Shuffle and Button Mapping. Mapping
   changes save once on return. Shuffle is off on launch.
4. The center button blanks only the screen. The shoulder buttons continue
   to work while the screen is blank. See [hardware observations](TESTING.md#physical-smoke-checks-already-confirmed)
   for what has been tested.

The decoder handles MP3 at the source rate and uses the existing ALSA
library. The Music process drops to UID/GID 1001 before opening any music
file. Only this app's group is granted audio playback and DATA write
access alongside root. User scripts still run as UID/GID 1000, and the
data partition stays noexec. The player runs only when opened.

## System volume

Flip applies a software volume of **50/100** at boot unless a valid value was
saved on DATA. Use **Settings → Sound**, then **Left/Right** to adjust in 5% steps.
Each successful change takes effect immediately and is saved as
`DATA/.flip-volume-percent`. Values from the old `DATA/.flip-volume`
file still map to the same hardware gain. The physical wheel still controls the
output; start with the wheel low when trying a higher software level.

The codec initializes below the 50% software default. Flip explicitly sets
the saved level after mounting DATA without changing the gain ceiling.
Settings reads the current software level from the driver, including temporary
changes made with **Center + Up/Down**.
The shortcut does not change the saved value.

The player still runs unprivileged. Settings uses Flip's finer controls alongside the original
[Miyoo mixer interface](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/sound/soc/suniv/miyoo.c#L444-L484).

## Build and verification

Run the repository build as usual. It checks the hashes of mpg123 1.34.0
and the Debian armel ALSA development headers. It builds only the fixed-point
mpg123 library and links to the already-packaged musl ALSA library. The
upstream license and authors are copied into the image. No music is bundled.

ARM926 QEMU tests cover native mono/stereo MP3 decoding at multiple rates,
seek, pause, EOF, corrupt files, library/album traversal, the mapping editor,
and gesture exclusivity. Playback uses a software ALSA sink: speaker and jack
output, membrane key timing, lid behavior, and power measurements need hardware.

Use `flip-launcher --frame music-library library.ppm` (or
`music-playing`, `music-options`, `music-mapping`) to render the real
framebuffer layout with sample data. This does not start audio.

[mpg123]: https://www.mpg123.de/
[Apaczer's Miyoo port of GMU]: https://github.com/Apaczer/gmu/tree/daa7ec6b87619491a218c4312f01debac8d046a6

Long Now Playing titles scroll after a short pause and restart on a track change. The title keeps the original letter case. Accented letters such as ú scroll as one character. The animation stops while the screen is off.
