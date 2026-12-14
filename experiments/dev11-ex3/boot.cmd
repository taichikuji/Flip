echo "Flip dev11-ex3: starting Linux 6.18"
setenv bootargs "console=tty0 root=/dev/mmcblk0p2 rootwait ro quiet"
if load mmc 0:1 0x80C00000 flip-v90.dtb && load mmc 0:1 0x80008000 zImage; then
    bootz 0x80008000 - 0x80C00000
fi
