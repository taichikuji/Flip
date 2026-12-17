run bootcmd_args
setenv bootargs "${bootargs} rootfstype=squashfs"
if load mmc 0:1 0x80C00000 suniv-f1c100s-miyoo.dtb && load mmc 0:1 0x80008000 zImage; then
    bootz 0x80008000 - 0x80C00000
fi
