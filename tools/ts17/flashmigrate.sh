#!/bin/bash
# flashmigrate.sh IMAGE CARDDIR : flashwatch.sh (download mode -> flash ->
# boot), wait up to 3 min for the card as E:, then cardmigrate.sh CARDDIR
# (the old .rockbox kept beside the new). For a build whose module ID
# differs from the card's. Run from tools/ts17.
S=$(cd "$(dirname "$0")" && pwd)
CARD=${CARD:-/e}
SRC=${2:?usage: flashmigrate.sh IMAGE CARDDIR}
[ -d "$SRC" ] || { echo "no card folder $SRC"; exit 2; }
bash "$S/flashwatch.sh" "$1" || exit $?
for i in $(seq 1 90); do
  [ -d "$CARD/.rockbox" ] && break
  sleep 2
done
[ -d "$CARD/.rockbox" ] || { echo "$(date +%T) no $CARD within 3 min: card not migrated"; exit 4; }
echo "$(date +%T) $CARD is there"
sleep 3
CARD=$CARD bash "$S/cardmigrate.sh" "$SRC"
