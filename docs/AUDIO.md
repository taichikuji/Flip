# V90 audio

Flip applies a software volume of **5/10** at boot unless a valid value was
saved on FLIPDATA. Use **Settings → Sound**, then **Left/Right** to adjust.
Each successful change takes effect immediately and is saved as
`FLIPDATA/.flip-volume`. The physical wheel still controls the output;
start with the wheel low when trying a higher software level.

The old codec driver reports 5 at startup but initializes the mixer's gain
below the value it applies when asked to set 5. Flip explicitly sets the
level after mounting FLIPDATA. Settings reads the current software level
from the driver, including temporary changes made with **Center + Up/Down**.
The shortcut does not change the saved value.

The player still runs unprivileged. The Settings process uses the
[pinned Miyoo mixer interface](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/sound/soc/suniv/miyoo.c#L416-L449).
