#!/bin/bash
# flashsync.sh IMAGE CARDDIR : flashwatch.sh (download mode -> flash -> boot),
# then wait up to 3 min for the card as E: and make E:/.rockbox match CARDDIR
# (a staged .rockbox folder). Run from tools/ts17 (lark.exe built here).
# IMAGE is mkimage.sh's output (the image behind the stub, for NOR 0x15000).
S=$(cd "$(dirname "$0")" && pwd)
CARD=${CARD:-/e}
SRC=${2:?usage: flashsync.sh IMAGE CARDDIR}
[ -d "$SRC" ] || { echo "no card folder $SRC"; exit 2; }
bash "$S/flashwatch.sh" "$1" || exit $?
for i in $(seq 1 90); do
  [ -d "$CARD/.rockbox" ] && break
  sleep 2
done
[ -d "$CARD/.rockbox" ] || { echo "$(date +%T) no $CARD within 3 min: card not updated"; exit 4; }
echo "$(date +%T) $CARD is there"
sleep 3
node "$S/cardsync.js" "$SRC" "$CARD/.rockbox" | grep -v "only on card:"
echo "$(date +%T) done"
