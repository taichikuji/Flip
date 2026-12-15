# V90 audio

Flip applies a software volume of **50/100** at boot unless a valid value was
saved on FLIPDATA. Use **Settings → Sound**, then **Left/Right** to adjust in 5% steps.
Each successful change takes effect immediately and is saved as
`FLIPDATA/.flip-volume-percent`. Values from the old `FLIPDATA/.flip-volume`
file still map to the same hardware gain. The physical wheel still controls the
output; start with the wheel low when trying a higher software level.

The codec initializes below the 50% software default. Flip explicitly sets
the saved level after mounting FLIPDATA without changing the gain ceiling.
Settings reads the current software level from the driver, including temporary
changes made with **Center + Up/Down**.
The shortcut does not change the saved value.

The player still runs unprivileged. Settings uses Flip's finer controls alongside the original
[Miyoo mixer interface](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/sound/soc/suniv/miyoo.c#L444-L484).
