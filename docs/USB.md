# USB on Flip

Original Powkiddy V90 only. USB starts off. Use a known data cable and keep the
same Mac port and cable while comparing modes. The on-screen message means the
gadget started on Flip, not that it connected to the Mac.

1. Choose **USB Tools → Serial Console** on the V90. This exposes a development
   root shell without a password, so only turn it on with a trusted host.
2. On the Mac, run `ioreg -p IOUSB -w0` and `ls /dev/cu.*`. Expect one new USB
   device and a new `/dev/cu.usbmodem…` port. Open that exact port using
   `screen /dev/cu.usbmodem… 115200`, press Return, and try `uname -a`.
   Exit screen with Ctrl-A, then K. If you reconnect the cable, select Serial
   Console again if the initial shell does not return.
3. On Flip select **File Transfer**. The serial port disconnects. Open the
   device in an MTP client and browse **DATA**, the actual SD card data volume.
   This is MTP, not a Finder drive. Copy files to **Music**, **ROMs** or **Apps**;
   the responder writes directly to the card. Verify persistence with the
   original V90 checklist below.
   File Transfer grants read/write access to DATA to the connected computer.
   Use a trusted host, and finish your transfers before choosing **USB Off**
   or shutting down.
4. Choose **USB Off** to close access. If either mode fails to appear on the
   Mac, choose **Save USB Log** while the cable is still connected and before
   changing modes. After a clean shutdown, `FLIPUSB.TXT` is on **BOOT** (older cards: **FLIPBOOT**).
   It records the MUSB role, UDC state and whether a gadget-side tty exists.
   A gadget-side tty is not proof of host enumeration.

**Battery:** the System screen shows measured millivolts or `BAT UNKNOWN`.
No estimated percentage or automatic shutdown is enabled. Note the reading
while on battery and while plugged in; there is no need to run the battery flat.

**Audio:** dev7 keeps the same tone and test controls, but enters at level 5
after the report of loud speaker buzz at 7 and above. This is not a buzz fix.

## Original V90 checks for Mimitchi and Iván

1. Use a spare card. Confirm BOOT and SYSTEM in the image and DATA after
   first setup. Confirm an existing backed-up card retains its old labels
   and files without a setup prompt. Never flash over the card under test.
2. On macOS, run `dd if=/dev/urandom of=sample.bin bs=1048576 count=6`
   and `shasum -a 256 sample.bin`. Enable File Transfer. In an MTP client
   verify only DATA appears. Upload the file, download it into a separate
   folder and compare SHA-256. Explorer should ask you to turn USB off.
3. Finish the transfer, turn USB off, unplug, shut down, power cycle, then
   reconnect and download again. Compare the hash. Switch to Serial Console
   and back to USB Off. Check that the SD copy still matches in a card reader.
4. In Explorer create a folder, create `note.txt`, type two lines and save.
   Reopen it, edit, cancel and test both choices in the discard prompt.
   Rename it, try a conflicting name, then verify the contents after reboot.
   Opening `sample.bin` must leave it untouched.
5. In Terminal type `id` and `uname -a`. Check Shift, Backspace, Start,
   keyboard placement, then press center while `sleep 60` runs. Verify
   display and controls return, play an MP3 in Music, try GMU and shut down.
