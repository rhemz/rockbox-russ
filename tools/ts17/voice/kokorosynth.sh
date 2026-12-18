#!/bin/bash
# kokorosynth.sh LIST OUTDIR VOICE [JOBS] : one WAV per "ID<TAB>TEXT" line
# of LIST (voicestrings.pl's output), spoken by Kokoro voice VOICE (names in
# kokoro-env.sh). VOICE_PAUSE is skipped (Rockbox ships it). The command-line
# tool speaks one clip per run (~3 s of it loading the model), so JOBS runs
# go at once (default: the CPU count, at most 16). A clip that fails is
# reported and left out.
set -e
. "$(dirname "$0")/kokoro-env.sh"
LIST=${1:?usage: kokorosynth.sh LIST OUTDIR VOICE [JOBS]}
OUT=${2:?usage: kokorosynth.sh LIST OUTDIR VOICE [JOBS]}
SID=$(kokoro_sid "${3:?usage: kokorosynth.sh LIST OUTDIR VOICE [JOBS]}")
JOBS=${4:-$(n=$(nproc); echo $((n < 16 ? n : 16)))}   # each run loads the model (~300 MB)
kokoro_check
mkdir -p "$OUT"

one() {
    local id=$1 text=$2
    # a leading '-' would read as an option
    case "$text" in -*) text="minus ${text#-}" ;; esac
    kokoro_say "$SID" "$OUT/$id.wav" "$text" >/dev/null 2>"$OUT/$id.err" &&
        rm -f "$OUT/$id.err" || echo "FAIL $id: $text"
}

n=0
while IFS=$'\t' read -r id text; do
    [ -n "$id" ] && [ "$id" != VOICE_PAUSE ] && [ "$text" != " " ] || continue
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || true; done
    one "$id" "$text" &
    n=$((n + 1))
done < "$LIST"
wait
echo "synthesized $(ls "$OUT"/*.wav 2>/dev/null | wc -l) of $n clips ($3)"
