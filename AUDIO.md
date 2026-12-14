# Flip dev7: test the V90 audio outputs

The built-in Test Audio screen was used through dev9 and has since been
removed. The headphone and speaker paths were audible on a physical V90.
The notes below are historical and apply to the older builds.

Test Audio uses the same brief full-scale tone as dev5, with a separate software
volume control. Dev7 starts at level 5 to avoid the reported loud buzz at 7 and above; 7 is the setting shipped in
MiyooCFW Beta 2 musl. Changing the software level does not turn the physical wheel.

1. With the headphone jack empty, start with the wheel at minimum.
2. Open **Test Audio** with **A**. Press **A** again to play the tone. Raise the
   wheel gradually on the speaker, then leave it in place while comparing.
3. Press **Left/Right** to adjust software volume immediately, then **A** to
   replay the same tone. **B** returns to the main menu. The level is not saved
   across reboots. Opening the screen or changing level never plays a sound.
4. Turn the wheel back down before connecting or wearing headphones. Compare
   the 3.5 mm output separately; note whether plugging in headphones mutes the speaker.

If the tone is still too quiet, note which software levels you compared and
read `FLIPAUDIO.TXT` from **FLIPBOOT** after a clean shutdown. It records the
driver-reported level, ALSA devices and last playback result. **Tone sent**
means ALSA accepted playback, not that the tone was audible. **Mixer unavailable**
means Flip could not apply or read back the level; returning and reopening retries.

The volume requests follow the [pinned Miyoo codec driver](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/sound/soc/suniv/miyoo.c#L444-L478).
USB-C headphones are not supported: the inherited kernel lacks USB Audio Class
support, and passive analog audio over USB-C is not established for the original V90.
