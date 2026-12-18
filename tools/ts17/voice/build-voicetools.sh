#!/bin/bash
# build-voicetools.sh : host tools for voice files into $VOICETOOLS:
# rbspeexenc, rbspeexdec, voicefont, wavtrim. Run in MSYS2 bash (gcc, make).
# rbspeex's Makefile adds -mno-cygwin unless CPPDEFINES is overridden.
set -e
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)       # this Rockbox tree
T=${VOICETOOLS:?set VOICETOOLS to a folder for the voice tools}
mkdir -p "$T/obj"
cd "$R/tools/rbspeex"
make CC=gcc AR=ar CPPDEFINES=none TARGET_DIR="$T/" BUILD_DIR="$T/obj" ../rbspeexenc ../rbspeexdec
mv -f ../rbspeexenc.exe ../rbspeexdec.exe "$T/" 2>/dev/null || mv -f ../rbspeexenc ../rbspeexdec "$T/"
cd "$R/tools"
gcc -O2 voicefont.c -o "$T/voicefont"
gcc -O2 wavtrim.c -o "$T/wavtrim"
ls -l "$T"
