# tools/ts17: Windows dev tools for the TS17

PC-side tools for working on a TS17 from Windows (the Linux loop is
auto-rockbox). Not used by the release build.

| File | What |
|---|---|
| `lark.cs` | Download-mode tool (USB 10d6:10d6 over WinUSB): RAM, keys, flash. Build: `C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /platform:x64 /out:lark.exe lark.cs`. Loads `hook.bin`, `ops.bin`, `rescue.bin` from its folder (sources in `payloads-src/`). Flash writes only NOR 0x14000-0x1bafff, and 0x14000 only with the pinned stub. |
| `usbramtest.cs` | Drives the USB RAM test image (`TS17_USB_RAMTEST`): picks the OUT DMA mode, writes and reads back its RAM disk, prints the player's STATS.TXT. With `--file PATH --mb N`, a checked write/read speed test on any drive (a normal build's card), the file deleted after. Build like `lark.cs` (`/out:usbramtest.exe usbramtest.cs`). No admin rights. |
| `mkimage.sh BUILD` | `rockbox.elf` -> `BUILD/rockbox-nor-15000.bin`: checks the image's first sector is the pinned stub (sha256 aa13ea64...44f0f), then drops it |
| `flashwatch.sh IMAGE` | waits up to 2 h for download mode, clears the report block, writes the changed sectors at NOR 0x15000 (read back), cold-boots |
| `flashsync.sh IMAGE CARDDIR` | flashwatch, then waits for the card as E: (`CARD=/x` for another letter) and makes `E:/.rockbox` match CARDDIR by SHA-256 (never deletes) |
| `cardsync.js SRC DST [--dry]` | the sync alone |
| `flashmigrate.sh IMAGE CARDDIR` | flashwatch, then `cardmigrate.sh`: for a new module ID, the card's `.rockbox` replaced by CARDDIR (old one kept as `.rockbox-before-<date>`; settings, resume, playlist, clock state, bookmarks, database, presets carried over) |
| `fulltar.sh BUILD` | `BUILD/rockbox-full.tar` as `make fulltar` makes it, past the C++ games GCC 15 can't build |
| `stagecard.sh BUILD OUT` | the card folder `OUT/.rockbox` from the full tar, rocks.sh and the voice files |
| `voice/build-voicetools.sh` | rbspeexenc, rbspeexdec, voicefont, wavtrim into `$VOICETOOLS` |
| `voice/get-kokoro.sh` | fetches the neural voice tools into `$TOOLS` (default `rea\tools`): sherpa-onnx v1.13.8 and the Kokoro English model, checked against pinned sha256 |
| `voice/voice-samples.sh OUTDIR` | a few menu phrases in each of Kokoro's 11 voices, as spoken and as the player plays them (after Speex), to pick a voice |
| `voice/make-voice.sh LANG [VOICE]` | `$BUILD/voice-LANG/`: LANG.voice and its .talk clips for the build's string set, spoken by a Kokoro voice (default: the owner's pick per language) or a Windows voice ("Microsoft ...") |
| `lngcheck.js`, `lngdump.js` | check a .lng file's string numbering against the build's lang_core.c |
| `crlfedit.js FILE EDITS.json` | exact-text edits that keep CRLF line ends |
| `report.js`, `fb2png.js`, `stage-modules.js`, `cardpush.js`, ... | bring-up helpers from the independent port (report block decoder, framebuffer to PNG, module staging, flash-based card push) |
| `ghidra_scripts/` | stock firmware analysis (analyst work only: see AGENTS.md) |

Run the shell scripts from Git Bash (flash, sync) or the MSYS2 bash with
the Arm toolchain on PATH (mkimage, voice).
