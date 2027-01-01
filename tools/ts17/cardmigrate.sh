#!/bin/bash
# cardmigrate.sh CARDDIR : replace E:/.rockbox with the staged CARDDIR (after
# a module build ID change: every codec and plugin must match the firmware).
# The old folder is kept whole as E:/.rockbox-before-<date>, so going back is
# a rename. The owner's own files are carried over: settings, resume point,
# playlist, the clock's state and rate (rtc.dat), bookmarks, the database,
# FM and recording presets, Bluetooth pairings, the player's name, and what
# the plugins saved beside themselves (games, scores, settings).
# Run from tools/ts17 with the player on its USB screen.
# If the copy breaks off (the drive went away), the card is left with the
# old folder aside and an incomplete new one. Plug in again and finish with
#   RESUME=.rockbox-before-<date> bash cardmigrate.sh CARDDIR
# which skips the rename, copies what is missing or differs, and carries
# the owner's files from that old folder.
set -e -o pipefail
S=$(cd "$(dirname "$0")" && pwd)
CARD=${CARD:-/e}
SRC=${1:?usage: cardmigrate.sh CARDDIR}
[ -d "$SRC" ] || { echo "no card folder $SRC"; exit 2; }
[ -d "$CARD/.rockbox" ] || { echo "no $CARD/.rockbox"; exit 2; }
if [ -n "$RESUME" ]; then
    OLD="$CARD/$RESUME"
    [ -d "$OLD" ] || { echo "no $OLD"; exit 2; }
    echo "$(date +%T) resuming: old folder is $OLD"
else
    OLD="$CARD/.rockbox-before-$(date +%Y%m%d-%H%M%S)"
    mv "$CARD/.rockbox" "$OLD"
    echo "$(date +%T) old folder kept as $OLD"
    mkdir "$CARD/.rockbox"
fi
node "$S/cardsync.js" "$SRC" "$CARD/.rockbox" | tail -3 || {
    echo "$(date +%T) CARD COPY FAILED: $CARD/.rockbox is incomplete." \
         "Plug in again, then: RESUME=$(basename "$OLD") bash cardmigrate.sh $SRC"
    exit 5
}
for f in config.cfg .resume.cfg .playlist_control rtc.dat most-recent.bmark \
         kids_config.cfg .kids_resume.cfg bluetooth.dat playername.txt \
         "$OLD"/database*.tcd "$OLD"/*.bmark; do
    f=${f#"$OLD"/}
    if [ -f "$OLD/$f" ] && [ ! -e "$CARD/.rockbox/$f" ]; then
        cp -p "$OLD/$f" "$CARD/.rockbox/$f"; echo "kept $f"
    fi
done
# kids: this player's kids mode state and plugin list (kids/state.cfg,
# kids/plugins.txt); the golden files beside them come from the new build
for d in fmpresets recpresets eqs playlist_catalog kids; do
    if [ -d "$OLD/$d" ] && [ -n "$(ls -A "$OLD/$d")" ]; then
        mkdir -p "$CARD/.rockbox/$d"
        cp -pn "$OLD/$d"/* "$CARD/.rockbox/$d/" 2>/dev/null || true
        echo "kept $d/"
    fi
done
# what plugins saved under rocks/: all that is not part of a build
( cd "$OLD" && find rocks -type f ! -name '*.rock' ! -name '*.ovl' ! -name '*.lua' ) |
while IFS= read -r f; do
    if [ ! -e "$CARD/.rockbox/$f" ] && [ -d "$CARD/.rockbox/${f%/*}" ]; then
        cp -p "$OLD/$f" "$CARD/.rockbox/$f"; echo "kept $f"
    fi
done
sync
echo "$(date +%T) done: unplug, then turn the player off and on"
