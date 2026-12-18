#!/bin/bash
# get-kokoro.sh : fetch the neural voice tools into $TOOLS (portable, no
# install): sherpa-onnx's command-line TTS for Windows and the Kokoro
# English model (82M parameters, int8, 11 voices; Apache-2.0). Each archive
# is checked against the sha256 pinned below (GitHub's published digests)
# before it is unpacked. Safe to run again: what is there is kept.
#
# sherpa-onnx stays at v1.13.8: from v2.0 it no longer phonemizes with
# espeak-ng, which this Kokoro model (v0.19) needs.
set -e
. "$(dirname "$0")/kokoro-env.sh"
[ -d "$TOOLS" ] || { echo "set TOOLS to the folder for portable tools"; exit 2; }

SHERPA_URL=https://github.com/k2-fsa/sherpa-onnx/releases/download/v1.13.8/$SHERPA.tar.bz2
SHERPA_SHA=6dffdc715a4465b989446a6105265d2cb345e7101591a17d35534b6758f6e8df
MODEL_URL=https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/$KOKORO_MODEL.tar.bz2
MODEL_SHA=c9f0dd393615805b0bab050c340834d5e684e732aec91c0e860cd30e982c08bd

fetch() {  # NAME URL SHA256: into $TOOLS/NAME
    local name=$1 url=$2 sha=$3 tmp
    if [ -d "$TOOLS/$name" ]; then echo "have $name"; return; fi
    tmp=$(mktemp -d "$TOOLS/.get-XXXXXX")
    echo "fetching $url"
    curl -fsSL -o "$tmp/$name.tar.bz2" "$url"
    echo "$sha *$tmp/$name.tar.bz2" | sha256sum -c --quiet - ||
        { echo "$name: sha256 mismatch, not unpacked"; rm -rf "$tmp"; exit 3; }
    tar -xjf "$tmp/$name.tar.bz2" -C "$tmp"
    mv "$tmp/$name" "$TOOLS/$name"
    rm -rf "$tmp"
    echo "unpacked $TOOLS/$name"
}
fetch "$SHERPA" "$SHERPA_URL" "$SHERPA_SHA"
fetch "$KOKORO_MODEL" "$MODEL_URL" "$MODEL_SHA"
kokoro_check && echo "Kokoro ready: $KOKORO_TTS"
