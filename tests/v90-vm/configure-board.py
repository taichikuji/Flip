"""Adapt Linux's Versatile panel and keyboard, not Flip userspace."""
from pathlib import Path
import sys


def change(path, old, new):
    contents = path.read_text()
    if contents.count(old) != 1:
        raise ValueError(f"{path}: expected exactly one matching line")
    path.write_text(contents.replace(old, new))


src = Path(sys.argv[1])
dts = src / "arch/arm/boot/dts/versatile-ab.dts"
change(dts, 'compatible = "arm,versatile-tft-panel";', '''compatible = "panel-dpi";
                    panel-timing {
                        clock-frequency = <6500000>;
                        hactive = <320>;
                        vactive = <240>;
                        hfront-porch = <20>;
                        hback-porch = <38>;
                        hsync-len = <30>;
                        vfront-porch = <4>;
                        vback-porch = <15>;
                        vsync-len = <6>;
                    };''')
change(dts, "max-memory-bandwidth = <54000000>;", "max-memory-bandwidth = <14500000>;")
change(dts, 'reg = <0x5000 0x1000>;', '''reg = <0x5000 0x1000>;
                bus-width = <1>;
                non-removable;''')
change(src / "drivers/input/keyboard/atkbd.c", "input_dev->name = atkbd->name;",
       'input_dev->name = "miyoo_keypad"; /* Virtual Flip keyboard only. */')
# VersatilePB wiring in QEMU hw/arm/versatilepb.c differs from the real board DT.
change(src / "arch/arm/boot/dts/versatile-pb.dts",
       "interrupts-extended = <&sic 22 &sic 23>;",
       "interrupts-extended = <&sic 22 &sic 1>;")
# QEMU's pl110_versatile has PL111 register offsets and a 565 output mux,
# despite returning the PL110 part ID. Do not apply this to the real V90.
clcd = src / "drivers/video/fbdev/amba-clcd.c"
change(clcd, "if (amba_manf(fb->dev) == 0x41 && amba_part(fb->dev) == 0x111) {",
       'if (of_machine_is_compatible("arm,versatile-pb") ||\n'
       '\t    (amba_manf(fb->dev) == 0x41 && amba_part(fb->dev) == 0x111)) {')
change(clcd, "return fb->panel->caps ? 0 : -EINVAL;",
       'if (of_machine_is_compatible("arm,versatile-pb"))\n'
       '\t\tfb->panel->caps |= CLCD_CAP_565;\n\n'
       '\treturn fb->panel->caps ? 0 : -EINVAL;')
