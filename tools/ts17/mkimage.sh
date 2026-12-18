#!/bin/bash
# mkimage.sh BUILD_DIR : rockbox.elf -> BUILD_DIR/rockbox-nor-15000.bin, the
# image lark nor-image writes behind the rescue stub (NOR 0x15000, XIP
# 0x10001000). The ELF starts with the stub's sector (0x10000000); its bytes
# must be the pinned stub already on the player, then the sector is dropped.
set -e
B=${1:?usage: mkimage.sh BUILD_DIR}
PIN=aa13ea64f60a71227ae55318f91dac94d0f0e7220b6bf73f98b6067367c44f0f
arm-none-eabi-objcopy -O binary "$B/rockbox.elf" "$B/rockbox-full.bin"
stub=$(head -c 4096 "$B/rockbox-full.bin" | sha256sum | cut -d' ' -f1)
[ "$stub" = "$PIN" ] || { echo "stub sector is not the pinned stub ($stub)"; exit 1; }
tail -c +4097 "$B/rockbox-full.bin" > "$B/rockbox-nor-15000.bin"
ls -l "$B/rockbox-nor-15000.bin"
sha256sum "$B/rockbox-nor-15000.bin"
