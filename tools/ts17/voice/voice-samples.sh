#!/bin/bash
# voice-samples.sh OUTDIR ["TEXT"] : the same menu phrases in every Kokoro
# voice, to pick one by ear. For each voice two files: NN-VOICE.wav as
# spoken, and NN-VOICE-player.wav after Rockbox's voice compression (Speex,
# as make-voice.sh encodes it, decoded again), which is what the player
# plays. VOICETOOLS: the folder build-voicetools.sh filled (for the
# -player files; without it they are skipped).
set -e
. "$(dirname "$0")/kokoro-env.sh"
OUT=${1:?usage: voice-samples.sh OUTDIR ["TEXT"]}
TEXT=${2:-"Main Menu. Settings. General Settings. Database. Initialize Now. Now Playing. Shuffle. FM Radio. 87.5 megahertz. Battery: 45 percent. Rockbox."}
kokoro_check
mkdir -p "$OUT"
i=0
for v in $KOKORO_VOICES; do
    f=$(printf '%02d-%s' "$i" "$v")
    kokoro_say "$i" "$OUT/$f.wav" "$TEXT" >/dev/null 2>&1 &
    i=$((i + 1))
done
wait
if [ -n "$VOICETOOLS" ] && [ -x "$VOICETOOLS/rbspeexenc" ]; then
    for w in "$OUT"/[0-9][0-9]-*.wav; do
        case "$w" in *-player.wav) continue ;; esac
        "$VOICETOOLS/rbspeexenc" -q 7 -c 10 "$w" "${w%.wav}.spx" >/dev/null 2>&1
        "$VOICETOOLS/rbspeexdec" "${w%.wav}.spx" "${w%.wav}-player.wav" >/dev/null 2>&1
        rm -f "${w%.wav}.spx"
    done
fi
ls "$OUT"
