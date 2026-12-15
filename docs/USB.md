# Dev7 USB bring-up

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
3. On Flip select **Temporary files**. The serial port should disconnect; a new
   USB device should appear. This is **MTP**, not a Finder drive. If you already
   have an MTP client, copy out `FLIPTEST.TXT` and copy a small file back.
   The 4 MiB test volume is in RAM; it is erased on reboot and is never the SD
   card. Switch back to **Serial Console** to list `/run/flip-transfer` if desired.
4. Choose **USB Off** to close access. If either mode fails to appear on the
   Mac, choose **Save USB Log** while the cable is still connected and before
   changing modes. After a clean shutdown, `FLIPUSB.TXT` is on **FLIPBOOT**.
   It records the MUSB role, UDC state and whether a gadget-side tty exists.
   A gadget-side tty is not proof of host enumeration.

**Battery:** the System screen shows measured millivolts or `BAT UNKNOWN`.
No estimated percentage or automatic shutdown is enabled. Note the reading
while on battery and while plugged in; there is no need to run the battery flat.

**Audio:** dev7 keeps the same tone and test controls, but enters at level 5
after the report of loud speaker buzz at 7 and above. This is not a buzz fix.
