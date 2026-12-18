#!/bin/bash
# make-voice.sh LANG [VOICE] : LANG.voice, LANG.lng.talk and
# InvalidVoice_LANG.talk for a configured build's string set.
# VOICE is a Kokoro voice (kokoro-env.sh; neural, local, needs
# get-kokoro.sh once) or, if it starts with "Microsoft", a Windows voice
# (System.Speech, e.g. "Microsoft Zira Desktop"). Default: the owner's
# pick per language below.
# Run in MSYS2 bash after build-voicetools.sh. BUILD is a configured TS17
# build folder that has been built once (apps/genlang-features); VOICETOOLS
# the folder build-voicetools.sh filled.
# Output: $BUILD/voice-LANG/. The player loads /.rockbox/langs/<lang>.voice
# for the language in use, with no fallback: a voice per language you pick.
# A change to the build's string set (english.lang or the features) means
# making the voice files again, or the player refuses them as incompatible.
set -e
L=${1:?usage: make-voice.sh LANG [VOICE]}
case "$L" in                       # the owner's voices
    english-us) DEFAULT_VOICE=af_nicole ;;   # the owner's pick, 2026-12-18
    english)    DEFAULT_VOICE=bf_isabella ;; # the owner's pick, 2026-12-18
    *)          DEFAULT_VOICE=af_nicole ;;
esac
V=${2:-$DEFAULT_VOICE}
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)       # this Rockbox tree
B=${BUILD:?set BUILD to a built TS17 build folder}
T=${VOICETOOLS:?set VOICETOOLS to the voice tools folder}
PS=/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
W=$B/voice-$L
rm -rf "$W/wav"                    # no clips left from another voice
mkdir -p "$W/wav"
cd "$W"
"$R/tools/updatelang" "$R/apps/lang/english.lang" "$R/apps/lang/$L.lang" "$L.tmp" >/dev/null
perl "$R/tools/genlang" -o -t=ts17:$(cat "$B/apps/genlang-features") \
    -e="$R/apps/lang/english.lang" "$L.tmp" > "$L.vid"
case "$V" in
Microsoft*)
    perl "$H/voicestrings.pl" "$L.vid" "$R/tools/voice-corrections.txt" sapi Microsoft > strings.tsv
    "$PS" -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$H/voicesynth.ps1")" \
        -List "$(cygpath -w "$W/strings.tsv")" -OutDir "$(cygpath -w "$W/wav")" -Voice "$V"
    ;;
*)
    perl "$H/voicestrings.pl" "$L.vid" "$R/tools/voice-corrections.txt" kokoro Kokoro > strings.tsv
    bash "$H/kokorosynth.sh" "$W/strings.tsv" "$W/wav" "$V"
    ;;
esac
echo "$V" > voice-name.txt
enc() {  # every 8th wav from $1
    local i=0 f id
    for f in wav/*.wav; do
        if [ $((i % 8)) -eq "$1" ]; then
            id=$(basename "$f" .wav)
            "$T/wavtrim" "$f" 250 >/dev/null 2>&1
            "$T/rbspeexenc" -q 7 -c 10 "$f" "$id.enc" >/dev/null 2>&1 || echo "FAIL $id"
        fi
        i=$((i + 1))
    done
}
for k in 0 1 2 3 4 5 6 7; do enc $k & done; wait
"$T/rbspeexenc" -q 7 -c 10 "$R/tools/VOICE_PAUSE.wav" VOICE_PAUSE.enc >/dev/null
"$T/voicefont" "$L.vid" 254 ./ "$L.voice" >/dev/null
cp VOICE_LANG_NAME.enc "$L.lng.talk"
cp VOICE_INVALID_VOICE_FILE.enc "InvalidVoice_$L.talk"
ls -l "$L.voice" "$L.lng.talk" "InvalidVoice_$L.talk"
