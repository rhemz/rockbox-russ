# kokoro-env.sh : sourced by the Kokoro voice scripts. Where the tools are
# (TOOLS, default the rea workspace's tools folder beside this repo) and
# the model's voices.
KOKORO_H=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
KOKORO_R=$(cd "$KOKORO_H/../../.." && pwd)     # this Rockbox tree
TOOLS=${TOOLS:-$(cd "$KOKORO_R/../rea/tools" 2>/dev/null && pwd)}
SHERPA=sherpa-onnx-v1.13.8-win-x64-shared-MT-Release
KOKORO_MODEL=kokoro-int8-en-v0_19
KOKORO_TTS=$TOOLS/$SHERPA/bin/sherpa-onnx-offline-tts.exe

# Speaker ids 0-10 of kokoro-en-v0_19, in sherpa-onnx's order: a/b =
# American/British, f/m = female/male; "af" is the model's default blend.
KOKORO_VOICES="af af_bella af_nicole af_sarah af_sky am_adam am_michael bf_emma bf_isabella bm_george bm_lewis"

kokoro_sid() {  # VOICE -> speaker id
    local i=0 v
    for v in $KOKORO_VOICES; do
        [ "$v" = "$1" ] && { echo $i; return 0; }
        i=$((i + 1))
    done
    echo "unknown Kokoro voice '$1' (one of: $KOKORO_VOICES)" >&2
    return 1
}

kokoro_check() {
    [ -x "$KOKORO_TTS" ] && [ -f "$TOOLS/$KOKORO_MODEL/model.int8.onnx" ] ||
        { echo "no Kokoro tools in $TOOLS: run get-kokoro.sh" >&2; return 1; }
}

# kokoro_say SID WAV TEXT : one clip (Windows paths; no MSYS path mangling
# of the text)
kokoro_say() {
    local m w
    m=$(cygpath -w "$TOOLS/$KOKORO_MODEL")
    w=$(cygpath -w "$2")
    MSYS2_ARG_CONV_EXCL='*' MSYS_NO_PATHCONV=1 "$KOKORO_TTS" \
        --kokoro-model="$m\\model.int8.onnx" --kokoro-voices="$m\\voices.bin" \
        --kokoro-tokens="$m\\tokens.txt" --kokoro-data-dir="$m\\espeak-ng-data" \
        --num-threads=1 --sid="$1" --output-filename="$w" "$3"
}
