#!/bin/bash
# flashwatch.sh IMAGE : wait (up to 2 h) for the player in download mode, then
# clear the report, write the image behind the stub (changed sectors, read
# back) and cold boot it. Run from tools/ts17 (lark.exe built here). IMAGE: mkimage.sh output.
img="$1"
end=$((SECONDS + 7200))
until ./lark.exe ident >/dev/null 2>&1; do
  [ $SECONDS -ge $end ] && { echo "$(date +%T) gave up: no download mode in 2 h"; exit 3; }
  sleep 2
done
echo "$(date +%T) download mode"
./lark.exe ident
sleep 3
./lark.exe zero 0x01143000 0x200 || { sleep 3; ./lark.exe zero 0x01143000 0x200; }
for try in 1 2 3; do
  if ./lark.exe nor-image "$img"; then ok=1; break; fi
  echo "$(date +%T) nor-image try $try failed"; sleep 3
done
[ -z "$ok" ] && { echo "$(date +%T) not flashed; player left in download mode"; exit 2; }
./lark.exe boot && echo "$(date +%T) booted $img"
