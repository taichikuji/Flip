# Tier 1 binary and source audit

Reference: MiyooCFW 2.0.0 Beta 2 MUSL and Flip Tier 1 at `44fb93f`.
This audit distinguishes upstream redistribution grants, embedded data,
and matching source. The unchanged local Tier 1 image is not the dev25
release. The official archive being downloadable does not
supply any missing rights to data compiled into the cores.

## Embedded data found in the laboratory image

| Core | Evidence in the shipped ELF | Decision |
|---|---|---|
| Snes9x 2002 | Exact 2,048-byte DSP‑1B data at `0x881dc` | Do not distribute the unchanged core. Rebuild without the hardware dump and test explicit handling of unsupported enhancement chips. |
| Snes9x 2005 | Same 2,048 bytes at `0xa20e8` | Same; check other embedded firmware before selecting a public build. |
| RACE | Complete 12,288-byte `koyote.bin` payload at `0x359a4` | Omit from public builds until the post-boot RAM dump has a verified grant or a clean replacement. |
| PicoDrive | Sega CD BIOS search is external; SVP loads from the cartridge. The 32X initialisation uses small built-in bootstrap code introduced by [the upstream replacement implementation](https://github.com/libretro/picodrive/commit/83ff19ec52ff47992b5d6ceda3900b914eda2123). | The [pinned terms](https://github.com/libretro/picodrive/blob/019421c9a1d70cc7d30ae4bfa60a79660a0e2bcd/COPYING) explicitly allow noncommercial redistribution with notices; include matching sources for the exact build and account for its dependencies. |
| gpSP | Embedded 16,384-byte OpenGBA replacement matches the pinned source | Include the assembly, corresponding source and build instructions. This is not a Nintendo BIOS. |

DSP‑1B range SHA‑256:
`8546cbac530830446bb8a277f6b139d4ad64d650bdbac7e4e150e2f095665049`.
Its SHA‑1 matches Libretro's `dsp1b.data.rom` in
[System.dat](https://github.com/libretro/libretro-database/blob/master/dat/System.dat).
The RACE range SHA‑256 is
`530080da0ed1b92b83668b0588849dc900c1f7e0db2396ac8eded713581e7194`.
Upstream [describes this as a post-boot RAM dump](https://github.com/libretro/RACE/blob/f65011e6639ccbbbb44b6ffa63ca50c070475df4/race-memory.c#L412-L472);
the exact source archive alone does not establish a grant for the dump.

The Snes9x base grants
([2002](https://github.com/libretro/snes9x2002/blob/540baad622d9833bba7e0696193cb06f5f02f564/src/copyright.h#L21-L35),
[2005](https://github.com/libretro/snes9x2005/blob/fd45b0e055bce6cff3acde77414558784e93e7d0/copyright#L168-L207))
permit noncommercial distribution with notices. That does not grant rights
to the hardware dump or supersede separate grants on linked code.

## Dev25 download

Dev25 is a **noncommercial experimental build**, not the unchanged Tier 1.
It includes 11 cores, keeps 256 MiB swap and does not change SD geometry.
For the binary, source sidecars and SHA-256 manifest use
[the dev25 prerelease](https://github.com/taichikuji/Flip/releases/tag/v0.0.1-dev.25).
The image was assembled on the `44fb93f` code base plus the substitutions
below. No external BIOS or games are included. Each component retains its
license; this release does not add commercial restrictions to independent
components that already permit commercial use.

- SNES uses rebuilt **Snes9x 2002 Plain** with no embedded DSP‑1B or original
  SPC700 IPL. Its [replacement IPL](https://github.com/monteslu/romdev/tree/3b6ef085)
  is MIT. Standard cartridges, including ROM + RAM/battery, are the target;
  games with enhancement chips such as Super Mario Kart and Star Fox are
  out of scope. The 2005 core is not included.
- Sega uses rebuilt **PicoDrive with Cyclone and CZ80**. The pinned
  [CZ80 notice](https://github.com/libretro/picodrive/blob/019421c9a1d70cc7d30ae4bfa60a79660a0e2bcd/cpu/cz80/readme.txt)
  expressly covers noncommercial use and redistribution with attribution
  to Stéphane Dallongeville. DrZ80 is not compiled in. Sega CD still
  needs a user-supplied BIOS.
- We omit RACE due to its embedded RAM dump, and use Gearboy for GB/GBC
  rather than also shipping Gambatte. Stella 2014 and Gambatte are withheld
  pending clarification of GPLv2-only plugin compatibility with the GPLv3
  frontend. None of the omitted stock binaries are bundled.
- The separate sources cover the modified cores and their build recipes,
  the V90 kernel and effective configuration, and the bootloader, runtime
  components, notices and image assembly instructions. We reproduced the
  V90 zImage and all 20 modules byte-for-byte, and reproduced both ARM core
  rebuilds from their source sidecars. The matching U-Boot source comes
  from the upstream release gitlink; we do not claim a bit-identical
  U-Boot rebuild.

In the 32 MiB ARM926 guest, SNES plain-cart fixture, Cave Story MD,
GBAtris and Celeste PS1 completed with no OOM. Sampled peak RSS was
13.6, 12.7, 9.5 and 17.4 MiB respectively. The tests used SDL dummy and
ALSA null and **do not** certify physical speed or audio on a V90.
Use one spare card, test those four systems, and keep the only copy of
your DATA/saves off that card. For PS1 check the in-game save and return
through Centre → Close Content; dev25 leaves automatic states off for PS1.
