#!/bin/bash
# fulltar.sh BUILD : BUILD/rockbox-full.tar (stagecard.sh's input), as
# `make fulltar` makes it, after `make -k` built what it could. `make
# fulltar` itself stops at the C++ plugins GCC 15 can't build (Arduboy,
# Pokitto); buildzip.pl only packs what exists. Run in MSYS2 bash.
set -e
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)          # this Rockbox tree
B=${1:?usage: fulltar.sh BUILD}
cd "$B"
[ -f rockbox.ts17 ] && [ ! rockbox.ts17 -ot rockbox.elf ] ||
    { echo "rockbox.ts17 missing or older than rockbox.elf: build first"; exit 2; }
rm -f rockbox-full.tar
perl "$R/tools/buildzip.pl" --app= -m '"ts17"' -i '"254"' \
    -o "$B/rockbox-full.tar" -z "tar -cf" -r "$R" --rbdir="/.rockbox" \
    -f 2 -DTS17_LARK rockbox.ts17
ls -l rockbox-full.tar
