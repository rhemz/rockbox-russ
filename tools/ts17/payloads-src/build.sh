#!/bin/sh
# Rebuild the download-mode payloads (GPL-2.0-or-later, from the earlier host
# tools). Outputs go to $OUT (default ./out); the copies lark loads are the
# pinned ones in host/.
#   hook.bin   rebuilds byte-identical with Arm GNU 15.2
#   ops.bin    same size, different bytes with Arm GNU 15.2 (compiler version);
#              the pinned host/ops.bin is the one in use
#   rescue.bin FROZEN: it is on the player at NOR 0x14000 and lark refuses any
#              other stub (sha256 aa13ea64...44f0f). rescue-lark.S is kept as
#              its source; it builds only inside a Lark Rockbox tree.
# Usage: TC=arm-none-eabi- sh build.sh
set -e
cd "$(dirname "$0")"
TC=${TC:-arm-none-eabi-}
OUT=${OUT:-out}
mkdir -p "$OUT"
${TC}gcc -mcpu=cortex-m4 -mthumb -c hook.S -o "$OUT/hook.o"
${TC}objcopy -O binary -j .text "$OUT/hook.o" "$OUT/hook.bin"
${TC}gcc -mcpu=cortex-m4 -mthumb -Os -ffreestanding -nostdlib -fno-builtin -Wall \
    -T gadget.ld ops.c -o "$OUT/ops.elf"
${TC}objcopy -O binary "$OUT/ops.elf" "$OUT/ops.bin"
sha256sum "$OUT/hook.bin" "$OUT/ops.bin" ../hook.bin ../ops.bin
