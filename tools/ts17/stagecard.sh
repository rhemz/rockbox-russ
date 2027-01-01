#!/bin/bash
# stagecard.sh BUILD OUT : the card tree (OUT/.rockbox) for a built TS17
# build folder, laid out as tools/yp3/release.sh does: fulltar, then
# rocks.sh for the plugins. Without the release's downloaded assets (the
# staged themes and RockGPT's models), with the voice files and .talk clips
# from BUILD/voice-<lang>/ (voice/make-voice.sh). OUT must not exist yet.
# Run in MSYS2 bash with the Arm toolchain on PATH, after a full make.
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
B=$(cd "${1:?usage: stagecard.sh BUILD OUT}" && pwd)
OUT=${2:?usage: stagecard.sh BUILD OUT}
[ ! -e "$OUT" ] || { echo "$OUT exists: give a new folder"; exit 2; }
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
( cd "$B" && make NODEPS=1 fulltar > "$OUT.fulltar.log" 2>&1 ) ||
    { tail -20 "$OUT.fulltar.log"; exit 1; }
tar -xf "$B/rockbox-full.tar" -C "$OUT"
rm -f "$OUT/.rockbox/rockbox.ts17"          # the firmware goes to flash
sh "$R/tools/yp3/rocks.sh" "$B" "$OUT"
tar -xf "$B/rockbox-full.tar" -C "$OUT" --skip-old-files \
    --exclude='*.rock' --exclude='*.ovl' .rockbox/rocks
# buildzip.pl on Windows reads CRLF lists and leaves names ending in a CR
# (a stray "viewers" file, empty folders): drop them
find "$OUT" -depth -name "*$(printf '\r')" -exec rm -rf {} +
for v in "$B"/voice-*/; do
    [ -d "$v" ] || continue
    cp "$v"*.voice "$v"*.talk "$OUT/.rockbox/langs/"
done
# kids mode's golden settings and plugin list (docs/ts17/kids-mode.md); a
# player's own state (kids/state.cfg, kids/plugins.txt) is never staged
mkdir -p "$OUT/.rockbox/kids"
cp "$R/tools/ts17/kids/default.cfg" "$R/tools/ts17/kids/plugins.default" \
   "$OUT/.rockbox/kids/"
echo "module ID $(sed 's/.*= //; s/;//' "$B/module_build_id.lds");" \
     "$(find "$OUT/.rockbox" -type f | wc -l) files," \
     "$(find "$OUT/.rockbox/rocks" -name '*.rock' | wc -l) plugins," \
     "$(ls "$OUT/.rockbox/codecs" | wc -l) codecs," \
     "$(ls "$OUT/.rockbox/langs" | grep -c '\.voice$') voice files"
