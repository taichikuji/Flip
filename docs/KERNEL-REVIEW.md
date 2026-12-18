# Linux on the original V90 · 16 December 2026

This review records the earlier Btrfs-based builds. For current SquashFS images and extraction instructions, see [Build Flip](BUILD.md).

**Keep the current kernel for users today. Port 6.18.y directly in isolation.**
5.15 has reached end of life. Staying indefinitely would make Flip responsible
for finding and backporting applicable fixes, including for filesystems and USB.
6.18 has a maintained base and upstream F1C100s audio support. The test port
links, but it increases the kernel footprint and there is no measured gain in
startup, playback or battery life. A black welcome screen, lost controls or
broken volume control would outweigh a version bump. Neither test build is
approved for a card. Q90 results cannot qualify a V90.

## Evidence and scope

Clean checkout and fetched main both pointed at
[a00b255adb3549efb009b2c39e75444944a6e2cc](https://github.com/taichikuji/Flip/tree/a00b255adb3549efb009b2c39e75444944a6e2cc).
No AGENTS.md. Reviewed the [build](BUILD.md), [sources](UPSTREAM.md),
[architecture](ARCHITECTURE.md) and [checklist](../checklist.md).

[Kernel.org support table](https://www.kernel.org/releases.html) and
[release feed](https://www.kernel.org/releases.json), checked on the date above.
The dates are projected upstream support horizons. The Miyoo tree has its own history.

| Line | Observed upstream release and peeled commit | Implication |
|---|---|---|
| 5.15 | 5.15.227, 2026-12-01, `9bdc23a21e3dd189f7352bc41f3c7f225a21ec07`, `iseol=true` | Even the last point release has no further normal upstream LTS coverage. Flip's 5.15.141 fork cannot be assumed to contain all later fixes. |
| 6.12 | [6.12.122](https://github.com/gregkh/linux/blob/d55bde4653692400e0cbb40c5400b295da34bf82/arch/arm/boot/dts/allwinner/suniv-f1c100s.dtsi), `d55bde4653692400e0cbb40c5400b295da34bf82`, Dec 2028 | Source comparison only. Same horizon as 6.18, no V90 target in the Allwinner Makefile, no suniv DMA or codec nodes in the SoC DTSI. Little reason to pay for a second port. |
| 6.18 | [6.18.68](https://github.com/gregkh/linux/tree/a3c82e3f4eda6662daba4bc5b67b4078cc76aa60), 2026-12-14, `a3c82e3f4eda6662daba4bc5b67b4078cc76aa60`, Dec 2028 | Newest Longterm. 7.3.9 was stable and 7.4-rc7 mainline. Recheck the latest 6.18.y before qualification. |

### A · what actually ships

* Inspected BOOT and restored SYSTEM from the retained main build (image SHA-256
  `05aaaaf7c27a90ecdd3f6bf192da95136ab83ecadb46783403944627d10b5e16`).
  Its zImage compared equal to the retained kernel output and the entire
  module directory matched the installation. [kernel/build.sh](../kernel/build.sh)
  starts from [MiyooCFW 437e6d57f136f50678c2327cc9d6200b44df9a28](https://github.com/MiyooCFW/kernel/tree/437e6d57f136f50678c2327cc9d6200b44df9a28),
  `miyoo_defconfig`, enables MULTIUSER, sets LOCALVERSION to `-miyoo-flip`
  and runs olddefconfig. Verified the resulting config against a regeneration.
  [Volume patch](../kernel/flip-volume-steps.patch) applied. Panel source
  matched the archive byte for byte. `FLIP_PANEL_SPLASH=1` is opt-in and
  [the splash patch](../kernel/flip-boot-splash.patch) is absent by default.
* [Image assembly](../scripts/build.py) extracts `suniv-f1c100s-miyoo.dtb`
  from the pinned [Beta 2 musl release](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2).
  The decompiled result says Miyoo Handheld, suniv-f1c100s, ARM926EJ-S,
  PWM1 on PE6, period 58824 ns, levels 0–100 by five, index 10.
  The DTB comes from the release independently of the kernel build.
* Confirmed `console.cfg` selects v90. The [U-Boot profile](https://github.com/MiyooCFW/uboot/blob/8b607b00bd13a828e61e9d14839037b36772ab0d/drivers/video/sunxi/sunxi_display.c)
  and embedded strings give keypad variant 5/layout 1 (Q90 uses 6), sound 1,
  motor 2 and st7789sfb lowcurrent. [boot.cmd](../scripts/boot.cmd) runs
  bootcmd_args then bootz at 0x80008000 with DTB at 0x80C00000.
  Loader defaults include rootwait and read-only /dev/mmcblk0p2.
* Both A and B have ARM multi-v5, MACH_SUNIV, CPU_ARM926T, AEABI, MMU,
  MULTIUSER, SECCOMP, modules and unload, devtmpfs automount, evdev, VT,
  fbcon, PCM, MMC_SUNXI, MSDOS_PARTITION, VFAT and BTRFS_FS built in.
  Same GCC 14.2.0 nolibc arm-linux-gnueabi, binutils 2.42, size optimization,
  gzip and HZ=100. No initramfs required for the SD root.

## Component matrix

P is the upstream compile probe. B is a separate link experiment using
Miyoo drivers. Paths below refer to the pinned trees above. Compare the
[6.18 SoC description](https://github.com/gregkh/linux/blob/a3c82e3f4eda6662daba4bc5b67b4078cc76aa60/arch/arm/boot/dts/allwinner/suniv-f1c100s.dtsi)
with the actual A DTB. No upstream V90 board file was found. For the main differences see
[Miyoo LCD](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/video/fbdev/st7789sfb.c),
[keypad](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/input/keyboard/miyoo_kbd.c),
[battery](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/power/supply/miyoo-battery.c),
[audio](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/sound/soc/suniv/miyoo.c)
and upstream [codec](https://github.com/gregkh/linux/blob/a3c82e3f4eda6662daba4bc5b67b4078cc76aa60/sound/soc/sunxi/sun4i-codec.c#L2285),
[DMA](https://github.com/gregkh/linux/blob/a3c82e3f4eda6662daba4bc5b67b4078cc76aa60/drivers/dma/sun4i-dma.c#L1411)
and [MUSB](https://github.com/gregkh/linux/blob/a3c82e3f4eda6662daba4bc5b67b4078cc76aa60/drivers/usb/musb/sunxi.c#L852).

| Component | A and required Flip interface | Upstream 6.18 and remaining work | V90 acceptance |
|---|---|---|---|
| ARM926 / suniv | Vendor common register helpers and arch-suniv headers | CPU, CCU, timer, IRQ, pinctrl and SRAM supported. B adds the helpers and headers for vendor consumers. Check register ownership, clock IDs, loader RAM fixup and serial1 PA2/PA3. | Verify actual command line, RAM, UART, cold boot to a responsive Home. |
| LCD / backlight | FB_MIYOO_VIDEO=y, FB_ST7789S=m, [flip-init](../rootfs/etc/flip-init) loads st7789sfb lowcurrent=1 in text mode. [Screen](../src/screen.c) maps 320×240 truecolor fb0 at 16, 24 or 32 bpp. | Generic fbdev and PWM_SUN4I exist. ST7789V support does not drive Miyoo's TCON CPU bus. B ports st7789sfb, adds TCON IRQ 29, enables sysmem helpers and replaces the old suniv-pwm binding. Audit PE10 IRQ, DMA mapping and teardown. No vendor video selector or motor interface in B. | Fresh welcome before A, no black wait, correct colors, 5% steps, screen off/wake during Music and safe shutdown prompt. |
| Buttons | KEYBOARD_MIYOO=y, [exact evdev name](../src/keypad.c) miyoo_keypad, vendor scanning and volume hooks | Input core present. B carries drivers/input/keyboard/miyoo_kbd.c. Generic gpio-keys alone cannot reproduce its scan and chord logic. Check GPIO numbering and timer lifetime. | All directions, simultaneous presses, shoulders, repeats, volume and center exit without stuck input. |
| Audio | SND_SUNIV_CODEC=y, PCM C0D0p for UID 1001, [miyoo_snd](../src/sound.c) ioctls 0x102/103 plus old steps | P builds sun4i-codec and sun4i-dma. A's codec node lacks reg, DMA channels, reset and clock names. Upstream expects codec IRQ 21 and audio routing. B retains patched sound/soc/suniv/miyoo.c and its direct DMA IRQ 18, disables competing DMA and codec drivers. Never bind both. A future ASoC conversion needs routing and volume ABI compatibility. | Start with wheel low. Test speaker, headphones, mute, 5% steps, resume, noise and underruns. |
| Battery | BATTERY_MIYOO=y, [voltage_now](../src/battery.c) in mV | LRADC exists. B reuses the vendor voltage reader at 0x1c23400, omitting optional flash/rumble timers tied to vendor PWM. Standard power_supply reports µV. Preserve scaling for unchanged userspace. | Compare voltage to A and meter, under load and charging. Check low bars. |
| USB serial / MTP | [flip-usb](../rootfs/etc/flip-usb) writes peripheral to a fixed musb-hdrc.1.auto/mode path, loads g_serial or g_ffs | MUSB_SUNXI, PHY_SUN4I_USB, dual role, USB_G_SERIAL=m and USB_FUNCTIONFS=m available. Enable PHY, OTG SRAM and controller. Verify sysfs path, VBUS and endpoint behavior before considering any glue patch. | USB off at boot, ttyGS0, DATA-only MTP, cable pull, reconnect, stop and reboot with matching file hashes. |
| SD / FAT32 / Btrfs | MMC0 one-bit, broken-cd, 3.3 V. BOOT p1, SYSTEM p2, swap p3, DATA p4 | Upstream MMC0 and filesystems built in. Retain one-bit wiring and mmc0 alias. No filesystem patch identified. Verify root discovery, partition reread and mount options. | New and prepared cards, legacy labels, large copy, no reformat or filesystem errors. |
| Shutdown | [flip-shutdown](../rootfs/etc/flip-shutdown) requests USB off, stops DATA, syncs and blanks backlight or shows status. Manual switch. | Generic halt and sync available. Depends on functional display, PWM, storage and gadget teardown. No automatic power-cut driver assumed. | Verify stop during playback and after MTP, wait for safe indication, confirm error path stays visible and check next boot. |

## Build results

Bytes, same toolchain. Module totals count stripped .ko files only.
GNU size sums text, data and BSS, including sections that may be freed.

| Artifact | A · 5.15.141-miyoo-flip | P · 6.18.68-flip-probe | B · 6.18.68-flip-link |
|---|---:|---:|---:|
| zImage | 2,802,712 | 3,085,328 | 3,084,192 |
| Image | 7,650,584 | 8,695,468 | 8,691,968 |
| vmlinux text + data + BSS | 5,783,002 | 6,562,013 | 6,529,989 |
| Board DTB | 6,293 | 7,414 | 7,470 |
| Modules | 258,492 (19) | 147,972 (9) | 164,752 (10) |

The retained image used an incremental #2 build (2,802,720 bytes, SHA-256
`c0d764c9e8014bacf6241d3a5932cc49ea820a75bf9a6c4375c6c4a44720a2f6`).
For A, regenerated the config, relinked with the builder's flip@build #1
metadata and compared all stripped modules to SYSTEM. They matched.
B adds 281,480 bytes compressed (+10.0%) and 746,987 bytes to the ELF
section sum. Both fit BOOT. The smaller module directory reflects omitted
panels and built-in drawing helpers. Neither number measures free RAM.

| SHA-256 | A | P | B |
|---|---|---|---|
| .config | `e4b6786573a9effe61e5cd85ed88bfdd714aa3a0eb68a420ff3864c7a303bdfa` | `b31d7dfb531a4ff5051db62eec27a6808adddb50e278fc5aa2b00ccec9decbf8` | `275be2f03b373c382c7152d128a0f1a42f5decb8488dce2fcd6b53918a0e4f66` |
| zImage | `a5ecd86c6e0f9e1c24bc06200473e124f2a0bbcabea904352e2af17bd5697d6e` | `fce6dacac8fe7f4ce2c75f7eed89ffea7ee3e5974ffa46ef2aff48536a87cfe4` | `83af60b9f7adf4508427cf64c8c897ea7ab64a208b401ef8a1b6aa58358125b3` |
| DTB | `cd4d625651ec6e309c6487c79f4eafe6cc20b30582450b244aa3aa0d7da2f266` | `e7932a9b3a5ad29d7bf6525e4ebd7b786c65489d79f19d63b38d50bbeb9050c5` | `d6c6354ad8f38a662866495f6a38b9c0564b78e613f3001fe56082394a597037` |

P built cleanly. The unmodified vendor object check against P failed with
`fatal error: asm/gpio.h: No such file or directory` and
`error: too many arguments to function 'class_create'`. Removing that include
exposed `'FBINFO_FLAG_DEFAULT' undeclared`, `implicit declaration of function 'del_timer'`,
the platform remove callback change to void and
`'struct snd_soc_dai_driver' has no member named 'probe'`.
The battery code also defines two module init paths when forced into a module.
B keeps it built in. The recipe below removes the empty DAI probe and adapts
those APIs. B linked with six missing-prototype warnings and one warning
about flushing system-wide workqueues. depmod reported no unresolved symbols.

**Before any hardware trial**, review the vendor drivers for teardown races,
DMA and pin conflicts, board routing and failure paths. In particular,
st7789sfb allocates with a device and frees with NULL, and the battery remove
path reads platform data the probe does not set. A timer rename cannot
establish safe removal. Validate DT bindings and early serial recovery.
The probe DTs deliberately omit SPI flash. B still has vendor register access,
a private volume ABI and an experimental codec node using the DMA interrupt.
Keep these changes isolated. [build.py](../scripts/build.py) still enforces the
production release and panel path. Any future integration must check each
accepted release against its own DTB, module paths and ABI.

## What passed

* Linux host, Debian 13. `./tests/host.sh` passed including first-use and
  prepared DATA, welcome, navigation, volume, playback to null and shutdown
  failure handling.
* Offline A/B. Rebuilt one SYSTEM with both release directories. Btrfs check,
  restored-tree comparison and B image ownership test passed (288 root-owned
  inodes). MBR, SPL/U-Boot gap, BOOT files except kernel and DTB, and all
  SYSTEM bytes matched between variants. On a sparse 2 GB fixture with FAT32
  DATA, switching A → B → A preserved the digest from SYSTEM through the end
  of the disk and a 5,243,007-byte file. No real card was written.
* ARM926 user-mode QEMU. Menu, launcher, storage fixtures (2/16/64 GB and
  legacy label), Music player harness as UID 1001 with null ALSA, and ARM
  uMTPrd over socket endpoints passed. Upload, responder restart and readback
  covered 5,243,007 bytes. These exercise the shared userspace on a host kernel.
  Neither ARM kernel was booted. Boot time, RAM, sustained stability, audible
  output, physical transfer speed and runtime per charge remain unmeasured.

## Hardware gate for Mimitchi and Iván

1. After review, use one backed-up spare original V90 card with both matched
   module trees on the same read-only SYSTEM. Record revisions, battery,
   charge, wheel, brightness, cable, host, SD model and workload hashes.
   Check first-use separately on disposable fresh media. Confirm each welcome
   page waits visibly for A and shutdown is safe before cycling power.
2. On the prepared card alternate A/B for ten cold boots each. Swap only the
   two BOOT files offline. Keep the same DATA, splash, settings and userspace.
   Verify `uname -r`, `/proc/cmdline`, FLIPBOOT.TXT and FLIPDMESG.TXT.
   Film switch-on to first accepted D-pad move. Report median, range, failures
   and missed keys. Repeat identical Home → Apps → Music navigation.
3. With identical monitoring on both runs, capture `/proc/meminfo` at Home
   after 30 s, during playback and MTP. Record MemAvailable minima, Slab,
   OOMs and dmesg errors. Play the same MP3 set for an hour, seek, pause,
   blank and wake, check underruns and shutdown. Separately run unplugged
   screen-off loops from equal full charges to the same safe cutoff, at least
   twice per variant. Do not infer autonomy from voltage bars.
4. Cycle serial → off → files → off. Transfer a fixed 64 MiB payload to DATA
   three times, time and hash both ways, disconnect and reboot. Check files,
   unmount and error indication. Follow the [USB protocol](USB.md).
5. Require zero black starts, storage corruption, hangs, stuck keys, audible
   dropouts or false safe indications. Investigate any repeatable regression
   in latency, memory headroom or battery life before promotion. Require
   verified rollback and another review of the then-current 6.18.y patches.

**Rollback** with the console off, restore the saved A zImage and
`suniv-f1c100s-miyoo.dtb` as a pair on BOOT with a reader, verify both
hashes, flush and eject. A's modules remain on SYSTEM. Boot and verify
release and DATA hashes. Never write a whole image over a prepared card.

## Reproduce outside the checkout

Use Bash and [build prerequisites](BUILD.md), mtools, btrfs-progs, kmod,
GNU binutils, static qemu-arm, ffmpeg and extra scratch space. Use the reviewed
checkout and an empty output path. Run the blocks in order in one shell.
The first command supplies a fresh control for anyone without a retained build.
All experiments below target ordinary files in a new directory. No device input. Leave FLIP_PANEL_SPLASH unset.

```bash
mkdir -p dist
./build.sh --keep-work dist/control.img
# Set work to the absolute "Build workspace kept at" directory printed above.
set -euo pipefail
: "${work:?set work first}"
repo=$PWD
IMG=$PWD/dist/control.img
export PATH="$work/tools/zig-x86_64-linux-0.15.2:$work/tools/usr/bin:$work/tools/usr/sbin:$PATH"
export LD_LIBRARY_PATH="$work/tools/usr/lib/x86_64-linux-gnu:$work/tools/lib/x86_64-linux-gnu"
export CROSS_COMPILE="$work/kernel/toolchain/gcc-14.2.0-nolibc/arm-linux-gnueabi/bin/arm-linux-gnueabi-"
A=$work/kernel/obj
P=$work/kernel/kernel-437e6d57f136f50678c2327cc9d6200b44df9a28
cd "$(mktemp -d)"
S=$PWD/linux-6.18.68
O=$PWD/obj
ln -s "$A" control
mcopy -i "$IMG@@1048576" ::zImage ::suniv-f1c100s-miyoo.dtb ::boot.scr .
cmp zImage "$A/arch/arm/boot/zImage"
"$A/scripts/dtc/dtc" -q -I dtb -O dts *.dtb >board
dd if="$IMG" of=system.img bs=1M skip=9 status=none
mkdir restore
unshare -r btrfs restore -mS system.img restore
diff -qr restore/lib/modules "$work/kernel/installed/lib/modules"
curl -fSLO https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-6.18.68.tar.xz
echo '9d7f704852de64d324b3583de3c639762895dfb4a00ef788a7109ac6591e340b  linux-6.18.68.tar.xz' | sha256sum -c -
tar xf linux-6.18.68.tar.xz
set -eu
export ARCH=arm KBUILD_BUILD_TIMESTAMP='2025-11-30 00:00:00 UTC'
export KBUILD_BUILD_USER=flip KBUILD_BUILD_HOST=build KBUILD_BUILD_VERSION=1
mkdir -p "$O"
cp "$A/.config" "$O/.config"
"$S/scripts/config" --file "$O/.config" --set-str LOCALVERSION '-flip-probe' \
    -d BASE_SMALL -e DMADEVICES -e DMA_SUN4I -e SND_SUN4I_CODEC -e PWM_SUN4I
make -C "$S" O="$O" olddefconfig
make -C "$S" O="$O" -j2 zImage modules allwinner/suniv-f1c100s-licheepi-nano.dtb
make -C "$S" O="$O" INSTALL_MOD_PATH="$O/mod" INSTALL_MOD_STRIP=1 modules_install
mkdir probe
cp "$O"/{.config,vmlinux,arch/arm/boot/{Image,zImage}} probe/
```

The [archive checksum](https://cdn.kernel.org/pub/linux/kernel/v6.x/sha256sums.asc)
was checked before extraction. BASE_SMALL changed from numeric 0 to boolean.
The Lichee target checks the upstream build only. Use this separate V90
description for the probe, derived from the inspected DTB and upstream DTSI.
P's headphone routing is a hypothesis.

```bash
cat >probe.dts <<'DTS'
// SPDX-License-Identifier: GPL-2.0-only
/dts-v1/;
#include "suniv-f1c100s.dtsi"

/ {
    model = "V90 compile probe";
    compatible = "allwinner,suniv-f1c100s";
    aliases { mmc0 = &mmc0; serial1 = &uart1; };
    chosen { stdout-path = "serial1:115200n8"; };
    supply: vcc3v3 {
        compatible = "regulator-fixed";
        regulator-name = "vcc3v3";
        regulator-min-microvolt = <3300000>;
        regulator-max-microvolt = <3300000>;
    };
    backlight {
        compatible = "pwm-backlight";
        pwms = <&pwm 1 58824 0>;
        brightness-levels = <0 5 10 15 20 25 30 35 40 45 50 55 60 65 70 75 80 85 90 95 100>;
        default-brightness-level = <10>;
    };
};
&mmc0 {
    vmmc-supply = <&supply>;
    bus-width = <1>;
    broken-cd;
    status = "okay";
};
&uart1 {
    pinctrl-names = "default";
    pinctrl-0 = <&uart1_pa_pins>;
    status = "okay";
};
&pio { pe6: pwm1-pins { pins = "PE6"; function = "pwm1"; }; };
&pwm {
    pinctrl-names = "default";
    pinctrl-0 = <&pe6>;
    status = "okay";
};
&otg_sram { status = "okay"; };
&usb_otg { dr_mode = "otg"; status = "okay"; };
&usbphy { status = "okay"; };
&codec {
    allwinner,audio-routing = "Headphone", "HP", "Headphone", "HPCOM";
    status = "okay";
};
DTS
"${CROSS_COMPILE}gcc" -E -x assembler-with-cpp -nostdinc -undef -D__DTS__ \
    -I "$S/include" -I "$S/arch/arm/boot/dts/allwinner" probe.dts -o probe.i
"$O/scripts/dtc/dtc" -I dts -O dtb -o probe.dtb probe.i
```

### Link experiment B

Apply once to the disposable extraction after saving P. All vendor files
come from the GPL kernel tree prepared by Flip, including the volume patch.
The added Kconfig and Kbuild entries apply unconditionally in this scratch tree.

```bash
V="$S/drivers/flipprobe"
mkdir "$V"
cp -r "$P/arch/arm/include/asm/arch-suniv" "$S/arch/arm/include/asm/"
cp "$P"/{arch/arm/mach-suniv/common,drivers/video/fbdev/st7789sfb,drivers/input/keyboard/miyoo_kbd,drivers/power/supply/miyoo-battery,sound/soc/suniv/miyoo}.c "$V/"
sed -i -e '\|^#include <asm/gpio.h>|d' \
    -e 's/class_create(THIS_MODULE, /class_create(/g;s/del_timer(/timer_delete(/g' \
    -e '/^static int \(suniv_battery\|myfb\)_remove(/,/^}/{
        s/static int/static void/
        /return 0;/d
    }' "$V"/*.c
sed -i 's/FBINFO_FLAG_DEFAULT/0/' "$V/st7789sfb.c"
sed -i '/^static int mycpu_dai_probe(/,/^}/d; /\.probe = mycpu_dai_probe,/d' "$V/miyoo.c"
# Keep voltage reads. Optional alerts depend on the fork PWM motor API.
sed -i '/^static int g_time_interval/,/^module_param(use_rumble/d; /^int flash_count/d;
    /^void _RumbleTimer/,/^module_exit(battery_exit)/d' "$V/miyoo-battery.c"
printf '%s\n' 'obj-y += common.o miyoo.o miyoo_kbd.o miyoo-battery.o' \
    'obj-m += st7789sfb.o' > "$V/Makefile"
printf '\nobj-y += flipprobe/\n' >> "$S/drivers/Makefile"
cat >> "$S/drivers/Kconfig" <<'KCONFIG'

config FLIP_LINK_TEST
    def_bool y
    select FB_SYSMEM_HELPERS
KCONFIG
"$S/scripts/config" --file "$O/.config" --set-str LOCALVERSION '-flip-link' \
    -d DMA_SUN4I -d SND_SUN4I_CODEC
make -C "$S" O="$O" olddefconfig
make -C "$S" O="$O" -j2 zImage modules
make -C "$S" O="$O" INSTALL_MOD_PATH="$O/mod" INSTALL_MOD_STRIP=1 modules_install
# The vendor audio driver handles the DMA interrupt directly.
sed '/^&codec {/,$d' probe.dts > link.dts
cat >>link.dts <<'DTS'
&dma { status = "disabled"; };
&codec { interrupts = <18>; status = "okay"; };
&lradc {
    compatible = "allwinner,suniv-f1c100s-battery";
    status = "okay";
};
&{/soc} {
    tcon0@1c0c000 {
        compatible = "allwinner,suniv-f1c100s-tcon0";
        reg = <0x01c0c000 0x1000>;
        interrupts = <29>;
        clocks = <&ccu CLK_BUS_LCD>, <&ccu CLK_TCON>;
    };
};
DTS
"${CROSS_COMPILE}gcc" -E -x assembler-with-cpp -nostdinc -undef -D__DTS__ \
    -I "$S/include" -I "$S/arch/arm/boot/dts/allwinner" link.dts -o link.i
"$O/scripts/dtc/dtc" -I dts -O dtb -o link.dtb link.i
depmod -n -e -F "$O/System.map" -b "$O/mod" 6.18.68-flip-link >/dev/null
size "$A/vmlinux" probe/vmlinux "$O/vmlinux"
stat -c '%s %n' "$A"/arch/arm/boot/{Image,zImage} probe/{Image,zImage} \
    "$O"/arch/arm/boot/{Image,zImage} *.dtb
sha256sum "$A"/{.config,arch/arm/boot/zImage} probe/{.config,zImage} \
    "$O"/{.config,arch/arm/boot/zImage} *.dtb
for tree in restore/lib/modules/* "$O"/mod/lib/modules/*; do
    find "$tree" -name '*.ko' -printf '%s\n' | awk '{n+=$1} END{print NR,n}'
done
```

### Offline comparison and rollback

Use the isolated files only. The 137 MiB initial image ends before DATA.
UUIDs and FAT timestamps can vary. Compare file contents on BOOT.

```bash
set -eu
cp -a restore shared
cp -a "$O/mod/lib/modules/6.18.68-flip-link" shared/lib/modules/
unlink shared/lib/modules/6.18.68-flip-link/build
truncate -s 128M both.btrfs
unshare -r mkfs.btrfs -q -K -O ^block-group-tree --rootdir shared -L SYSTEM both.btrfs
btrfs check --readonly both.btrfs
mkdir checkroot
unshare -r btrfs restore -mS both.btrfs checkroot
diff -qr --no-dereference shared checkroot
dd if="$IMG" of=A.img bs=1M count=9 status=none
cat both.btrfs >>A.img
mcopy -o -i A.img@@1048576 control/arch/arm/boot/zImage ::zImage
cp A.img B.img
dtb=suniv-f1c100s-miyoo.dtb
mcopy -o -i B.img@@1048576 "$O/arch/arm/boot/zImage" ::zImage
mcopy -o -i B.img@@1048576 link.dtb "::$dtb"
cmp -n 1048576 "$IMG" B.img
cmp -i 9437184 A.img B.img
mkdir fatA fatB
mcopy -i A.img@@1048576 '::*' fatA/
mcopy -i B.img@@1048576 '::*' fatB/
cmp fatA/zImage control/arch/arm/boot/zImage
cmp fatB/zImage "$O/arch/arm/boot/zImage"
cmp "fatA/$dtb" "$dtb"
cmp "fatB/$dtb" link.dtb
diff -qr --exclude=zImage --exclude="$dtb" fatA fatB
cp B.img rollback.img
mcopy -o -i rollback.img@@1048576 fatA/zImage "fatA/$dtb" ::
mkdir restored
mcopy -i rollback.img@@1048576 '::*' restored/
diff -qr fatA restored
cmp -i 9437184 A.img rollback.img
echo 'Pair and rollback OK'
python3 "$repo/tests/test_rootfs_image.py" B.img
set -eu
disk=rollback.img
truncate -s 2000000000 "$disk"
fixture() { qemu-arm -cpu arm926 checkroot/bin/flip-storage --fixture "$1" "$disk"; }
fixture prepare
truncate -s $((2000000000-143654912)) data.fat
qemu-arm -cpu arm926 -L checkroot checkroot/sbin/mkfs.fat -I -F 32 -n DATA -h 280576 data.fat
dd if=data.fat of="$disk" bs=1M seek=137 conv=sparse,notrunc status=none
fixture finish
head -c 5243007 /dev/urandom >payload
mcopy -i "$disk@@143654912" payload ::keep.bin
digest() { tail -c +9437185 "$disk" | sha256sum; }
before=$(digest)
for files in fatB fatA; do
    mcopy -o -i "$disk@@1048576" "$files/zImage" "$files/suniv-f1c100s-miyoo.dtb" ::
    fixture probe
    mcopy -i "$disk@@143654912" ::keep.bin - | cmp payload -
    test "$(digest)" = "$before"
    echo "$files OK"
done
```

### Shared userspace regressions

```bash
(cd "$repo" && ./tests/host.sh)
for app in menu launcher; do
    python3 "$repo/tests/test_$app.py" qemu-arm -cpu arm926 "$PWD/restore/bin/flip-$app"
done
python3 "$repo/tests/test_storage.py" "$IMG" "$PWD/restore/bin/flip-storage" \
    "$(command -v qemu-arm)" "$PWD/restore" "$work/tools/usr/bin"
python3 "$repo/tests/test_mtp_arm.py" "$PWD/restore"
```

Run Music separately against a disposable copy of the ALSA runtime.

```bash
mkdir -p music-build music-root/bin fixtures
cp -a restore/usr music-root/
bash "$repo/scripts/build-music.sh" "$work/mpg123.tar.bz2" "$work/alsa-dev.deb" \
    "$(command -v zig)" "$PWD/music-root" "$PWD/music-build"
zig cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os -UNDEBUG -dynamic -s \
    -I"$repo/src/music" -Imusic-build/mpg123-1.34.0/src/include \
    -Imusic-build/alsa-dev/usr/include "$repo/tests/music/test_player.c" \
    "$repo/src/music/player.c" music-build/mpg123-build/src/libmpg123/.libs/libmpg123.a \
    restore/usr/lib/libasound.so.2 -lm -o player
for rate in 22050 44100 48000; do
    channels=2
    if [[ $rate == 22050 ]]; then channels=1; fi
    ffmpeg -loglevel error -f lavfi -i "sine=duration=3:sample_rate=$rate" \
        -ac "$channels" "fixtures/s-$rate.mp3"
done
printf 'invalid audio' >fixtures/bad.mp3
unshare --map-user=1001 --map-group=1001 qemu-arm -cpu arm926 -L "$PWD/restore" \
    -U LD_LIBRARY_PATH -E ALSA_CONFIG_PATH="$repo/tests/alsa-null.conf" "$PWD/player" "$PWD/fixtures"
```
