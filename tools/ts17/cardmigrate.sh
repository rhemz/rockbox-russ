#!/bin/bash
# cardmigrate.sh CARDDIR : replace E:/.rockbox with the staged CARDDIR (after
# a module build ID change: every codec and plugin must match the firmware).
# The old folder is kept whole as E:/.rockbox-before-<date>, so going back is
# a rename; the owner's settings, resume point and playlist are carried over.
# Run from tools/ts17 with the player on its USB screen.
set -e
S=$(cd "$(dirname "$0")" && pwd)
CARD=${CARD:-/e}
SRC=${1:?usage: cardmigrate.sh CARDDIR}
[ -d "$SRC" ] || { echo "no card folder $SRC"; exit 2; }
[ -d "$CARD/.rockbox" ] || { echo "no $CARD/.rockbox"; exit 2; }
OLD="$CARD/.rockbox-before-$(date +%Y%m%d-%H%M%S)"
mv "$CARD/.rockbox" "$OLD"
echo "$(date +%T) old folder kept as $OLD"
mkdir "$CARD/.rockbox"
node "$S/cardsync.js" "$SRC" "$CARD/.rockbox" | tail -3
for f in config.cfg .resume.cfg .playlist_control; do
    if [ -f "$OLD/$f" ]; then cp -p "$OLD/$f" "$CARD/.rockbox/$f"; echo "kept $f"; fi
done
sync
echo "$(date +%T) done: unplug, then turn the player off and on"
