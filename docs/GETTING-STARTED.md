# Getting started with Flip

## Flash the microSD

Use an image for the **original Powkiddy V90**, not the V90S or Q90.

1. Download the flashable asset from [GitHub Releases](https://github.com/taichikuji/Flip/releases).
   Verify its SHA-256 against the matching checksum if provided. Use the
   `.img.xz` in balenaEtcher, or extract it to `.img` if Etcher does not
   recognize it.
2. In [balenaEtcher](https://etcher.balena.io/), choose **Flash from file**.
   Confirm the microSD's name and capacity before clicking **Flash!**:
   this erases the whole selected card. Wait for verification.
3. If macOS offers to initialize a partition, choose **Ignore**. Eject the
   card and insert it in the V90 with its power switch **OFF**.

## 1. First boot

Slide the power switch **ON**. No USB cable or button combination is needed.
On a compact image, press **A** at **Erase old DATA?** only after backing
up the card. Flip initializes 256 MiB of swap and sets up DATA automatically. When the screen says it is safe, move the
power switch **OFF**, then **ON**. Flip uses the card's free space for
**DATA**, the volume you can open on your computer. Leave **BOOT**
and **SYSTEM** alone. See [storage setup](STORAGE.md).

## 2. Find your way

| On Home | What you can do |
| --- | --- |
| **Recently Played** | Return to a recent game when history is available. |
| **Console name** | Press **A** to [browse games](RETROARCH.md) or **X** for console settings. Inside the list, **X** edits one game and **Y** rescans. Turn USB File Transfer off first. |
| **Settings** | Change theme, display brightness or volume, or open USB and power tools. |
| **Apps** | Open Music, Explorer, Terminal or an app from DATA. Press **X** for help adding one. |

Use the **D-pad** to move, **A** to open and **B** to go back.
**Settings → Help** shows the controls and file locations again.
On Home, **Start** asks you to confirm shutdown. The **centre button** turns just
the screen off and back on; it doesn't shut down Flip.

### Start with your last game

Scroll down in **Settings** to **Auto-start** and press **A** to switch between
**Off** (default) and **On**. After you open a game and exit normally, Flip remembers
it and tries it once at power-on. Music, Explorer, Terminal and other apps leave
the choice alone. The game starts normally with its usual core and BIOS.
Automatic state loading is disabled for this launch only. In-game saves
remain available.

**Hold B while powering on** until Home appears to skip the game once.
To disable it permanently, switch **Settings → Auto-start** off.
For manual setup, save once in Settings to import old preferences, then edit
`autostart=1` (on) or `autostart=0` (off) in
[`DATA/.flip-launch-config`](LAUNCHER.md#saved-settings). The old
`.flip-autostart` marker only works before migration.

If the last ROM is missing, Flip leaves the option on and never substitutes
a different game. Restore the file or play and exit another game to change
the target.

Use the centre button and **Close Content** to return to Flip, then press
**B** for Home. If automatic startup fails, Flip returns directly to Home.
Check the [boot log](DIAGNOSTICS.md#boot-to-game) before powering off.

## Shut down and remove the card

Press **Start** on Home or use **Settings → Shut down**. Wait until the
display goes dark or Flip says it is safe, then move the physical switch
to **OFF**. If Flip reports a cleanup failure, the card is not safe to
remove. Remove it only with the switch **OFF**.

## 3. Add music or an app

Connect with [USB File Transfer](USB.md), or shut down and put the microSD
in your computer. Open **DATA**:

- Put MP3s in **Music**. On the V90, open **Apps → Music** to play them.
- Put a trusted `.sh` shortcut or an entire folder with a `launch.sh` in **Apps**.
  Try [Hello Folder](examples/Hello%20Folder) and run it with **A**. It prints a
  message from a file in its folder. **B** returns to the list, **Y** refreshes it.

Turn File Transfer off before using files on Flip, or eject the card before reinserting it. See [using Flip Music](MUSIC.md)
or [making a shortcut with your own title and icon](LAUNCHER.md#apps) for more.

## 4. Explorer and editor

Turn **USB Tools → File Transfer** off first. In **Apps → Explorer** you start
at **DATA**. Use **Up/Down** to select, **Left/Right** to page, **A** to open
and **B** to go up or return to Apps. Folders show **Folder**. File sizes are bytes.

| Action | Control |
| --- | --- |
| New file / new folder / rename selection | X / Y / Select |
| Pick a key and type it | D-pad, then A |
| Toggle Shift / backspace / space | L1 / R1 / Y |
| Move one character | L2 / R2 |
| Insert a newline in the editor | X |
| Toggle between moving the cursor and picking keys | Select |
| Accept a name or save the document | Start |
| Cancel | B. If prompted, A discards edits and B keeps editing. |

Use printable ASCII names without leading dots or spaces, trailing spaces
or dots, or FAT-reserved characters. Names are limited to 255 bytes.
Rename stays in the same folder and never replaces an existing entry.
Explorer follows card order, shows six entries at a time and scans at most
128 entries per page. A page of hidden entries can be empty. Press Right
if the right arrow appears. It remembers 64 page positions per folder, then falls
back to the first page when going back. Depth is limited to 24 levels
including DATA. Hidden and system entries and links are skipped.

**A** opens supported text directly. Creating a text file makes an empty
file and starts the editor. Cancelling leaves the last saved content,
including that empty file. Supported names have no extension or end in
`.txt`, `.md`, `.ini`, `.cfg`, `.conf`, `.log`, `.csv`, `.m3u` or `.sh`.
Use up to 16 KiB of printable ASCII with LF line breaks. Tabs, CRLF,
BOMs, non-ASCII characters, binary data and other formats are rejected.
There is no document conversion. Save needs room for a second copy.
A write failure keeps your edits open. Retry with Start or cancel with B.
A sync warning after replacement means the new file is visible but its
persistence is uncertain. Shut down normally and check the card.

## 5. Terminal

Open **Apps → Terminal**. Use the D-pad and **A** to type `id`, then
**Start** to run it. Expect UID 1002. Try `pwd`, `uname -a` or
`ls /run/flip-data`. This is a real interactive Linux shell. Its temporary
home disappears on exit and it has read-only access to DATA. Never paste
or type commands from an untrusted source.

Hold **L1** for Shift, press **R1** for Backspace and **Select** for Tab.
**B** hides or reveals the keyboard. **X** moves it. The **center button**
ends the session, including running commands, and returns to Apps.
