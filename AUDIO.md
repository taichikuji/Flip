# Flip dev5: test the V90 audio outputs

Dev5 keeps the musl boot stack, graphical menu and power controls tested on
dev3. **Test audio** plays one faded, 0.75-second tone at full digital peak through the V90’s
built-in ALSA codec. It does not play at startup or change mixer settings.
There is no music player yet.

1. Flash the extracted dev5 image as described in [BUILD.md](BUILD.md).
   Reuse the known-good 16 GB test microSD; flashing erases it.
2. With the 3.5 mm jack empty, start with the physical volume wheel at minimum. Highlight **Test audio**, press **A**, and listen to the
   built-in speaker. Raise the wheel gradually if needed.
3. Turn the wheel down again before connecting/wearing wired 3.5 mm headphones.
   Then select **Test audio** again. Note
   whether you hear the tone in each output, and whether the speaker goes
   silent when you plug in the headphones. Both tests use the same output
   device; the wiring and driver decide where the sound goes.
4. If either path is silent, shut down, turn the switch OFF and read
   `FLIPAUDIO.TXT` from the Mac-visible **FLIPBOOT** partition. It shows the
   ALSA devices and playback exit status for the last attempt. **Tone sent**
   means ALSA accepted playback, not that sound was heard.

USB-C headphones are not supported by dev5. The inherited kernel does not
include USB Audio Class support. Digital USB audio would also require a
working host connection and power (see [MiyooCFW USB host notes](https://github.com/TriForceX/MiyooCFW/wiki/USB-Networking)).
Analog audio over USB-C is not established for the original V90 and is not
part of this test.
