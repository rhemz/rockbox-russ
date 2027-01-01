# k15 test plan: upstream up to 2026-12-28

k15 is k14 plus upstream's 59 commits from 2026-12-18 to 2026-12-28
(jaydens-tasty-slop/rockbox `8e6f7061fd`). Nothing of this fork's own
changed. k14's and k12's open checks stay in
[test-plan-k13.md](test-plan-k13.md) and
[test-plan-k12.md](test-plan-k12.md).

What matters for the TS17:

- **Playback faults fixed**
  - A song that fits the last few bytes of the buffer was read over every
    song in it, and the player crashed soon after.
  - A song's details (title, length, cuesheet) could be read from memory
    that had moved on: garbled text, or a play count on the wrong entry.
  - A song after an MP3 with a cover, in the same folder, could be skipped
    (a WMA behind it), or playback stood still.
  - A very short MP3 with an old-style tag could have the next song
    written into it while it was still being read.
  - A codec waiting in the buffer was opened again at each try (173 KB
    lost for AAC until the next boot).
  - Two quick seeks at the start of a song could lock up playback.
  - Opus and Vorbis start cleanly after a reset in the middle of a track.
- **More files play**
  - Fragmented MP4 (DASH and HLS downloads), AAC and ALAC.
  - Low-rate MP3s made by a current ffmpeg (they played nothing).
  - Broken MP4 files that hung the player.
- **Faster starts**
  - Long M4A/M4B audiobooks open without reading all their tables, and
    seek to the exact place.
  - Opus, Speex and Vorbis with a large cover start at once.
  - Seeks in long files take less time in the FAT.
- **Bluetooth**
  - A device that isn't paired can't pair itself with the player; only one
    you connect to from the menu can.
  - A headset that is switched off is called for 5 minutes at most, then no
    more. It was called every 15 s without end, which took battery.
- **Others**: a playlist of exactly 512 bytes no longer opens empty; the
  top folder of a FAT16 card reads right; Keybox no longer loses entries;
  the Solo puzzle ends properly when USB is plugged in.
- **Gone**: the Arduboy game Flappy Halloween (upstream took it out). It
  was on the k13 card, which k14 uses.

The rest is the YP3 family's: the YP3-A2 and YP3-C boards, languages in
flash, and its codecs.

Keys: the ring is M (top), previous (left), next (right), Back (bottom),
play/pause (centre); Vol+, Vol- and on/off are separate. Every path starts
at the **main menu**: hold previous in any list, or tap M on Now Playing.
Labels are as the player shows them in English (US); checked against the
code on 2027-01-01.

Images (built from branch `k15-upstream-sync`, 2027-01-01):

| | |
|---|---|
| Image | `rea\build\russ-ts17-k15\rockbox-ts17-russ-k15.bin` |
| sha256 | `8c58347dc2f9f0b6bca34a0e0e7b9466ff2b0d4b26751448cc2a56e5f9f174db` |
| Module ID | `0x7cf4cf83` (k14: `0x83c0a66f`) |
| Card folder | `rea\build\russ-ts17-k15-card\.rockbox` |

**Flashed 2027-01-01, card moved, all checks passed** (Results, below).

## 0. Flash and move the card (Claude does it, a few minutes)

The module ID changed, so every codec and plugin is replaced. The old
`.rockbox` is kept whole as `E:\.rockbox-before-<date>`; your settings,
resume point, playlist, clock state, bookmarks, database and presets carry
over. The image goes to NOR 0x15000 through the dev loop, inside fw0_sys,
as every build.

1. Plug the player into the PC. On the USB screen hold **on/off for 3 s**
   (download mode; the screen goes dark). A locked kid's player is
   charge-only and has no USB screen: open a parent session first (Vol+
   and play/pause held 2 s, then the PIN) and replug.
2. Tell Claude "it's in download mode". Claude runs, from `tools\ts17`:
   `bash flashmigrate.sh .../russ-ts17-k15/rockbox-ts17-russ-k15.bin .../russ-ts17-k15-card/.rockbox`
3. A kid's player starts locked after the flash, so open a parent session
   again and replug when the script waits for the card.
4. When Claude says it's done: unplug, turn the player off (hold on/off
   2 s), then on again.

**Going back to k14** if something is badly wrong: download mode as in
step 1, then Claude flashes
`rea\build\russ-ts17-k13\rockbox-ts17-russ-k14.bin` (`bash flashwatch.sh
<that file>`). On the PC, rename `E:\.rockbox` to `E:\.rockbox-k15` and
the newest `E:\.rockbox-before-<date>` back to `E:\.rockbox`.

## 1. Nothing broke

- [x] The player starts, and your settings, resume point, volume and clock
      are as you left them.
- [x] MP3, FLAC, Ogg and M4A files play, skip and seek (hold next or
      previous on Now Playing).
- [x] An album plays through several changes of song. Titles, lengths and
      covers are right at each change.
- [x] Plug into the PC: the drive shows up, and a file copies both ways.
- [x] Any plugin starts (Plugins > Games > 2048).

## 2. Playback

- [x] **A folder of mixed formats with covers** (MP3, then WMA, M4A or
      FLAC): Files > the folder > its first song. Let it run over two or
      three changes, and skip a few times. No song is skipped by itself and
      playback never stands still.
- [x] **A long audiobook** (M4A or M4B, several hours): it starts within a
      few seconds. Hold next on Now Playing to seek far in: playback goes on
      at the time shown. Leave it, play something else, and open it again.
- [x] **An Opus or Ogg file with a large cover**: sound within a second or
      two.
- [x] (If you have one) **A fragmented M4A** (a DASH or HLS download): it
      plays, shows its length and seeks.
- [x] Hold next twice in quick succession right as a song starts:
      playback goes on.

## 3. Bluetooth

Main menu > Settings > Bluetooth. Select "Bluetooth: Off" to turn it on.

- [x] **Scan and Connect** > your headphones, in pairing mode: they pair
      and play.
- [x] Turn the headphones off and on: they connect again by themselves
      (they are paired).
- [x] **Paired Devices** > the headphones > **Connect** with the
      headphones switched off: "Could not connect", and the player stays
      usable.

## 4. Kids mode

Kids mode's code didn't change and `check.sh` passes. One thing is
tighter: a headset that isn't paired can't pair itself with a locked
player.

- [x] On a kid's player, locked: the main menu has its six items, and a
      song from Files plays.
- [x] Locked: Bluetooth > Paired Devices > a paired headset connects.

## 5. Plugins (optional)

- [x] Plugins > Applications > **keybox**, if you use it: your entries are
      all there; delete the first, leave, open it again: the others are
      unchanged.
- [x] Plugins > Games > **sgt-solo**: open it, plug into the PC, unplug,
      then play an MP3. No crash.

## Build (2027-01-01)

- Source: branch `k15-upstream-sync`: k14 (rockbox-russ master
  `f3ac14253e`), then the merge of upstream `8e6f7061fd` (`5aa146fcef`).
  Two conflicts: `firmware/usbstack/usb_storage.c` (the RAM disk's memory
  kept, upstream's "no memory means no disk" added) and `tools/genlang`
  (our feature-keyed cache kept, upstream's write check added).
- Configured as k9-k14 (`--target=ts17 --ram=4 --type=N`,
  `TS17_RECOVERY_WATCHDOG`), Arm GNU 15.2, fresh build folder
  `rea\build\russ-ts17-k15`.
- Four new warnings outside the plugins, all in upstream's new code, read
  and harmless: `fat.c` (a macro branch that isn't taken), `mp4.c` and
  `fragments.c` (a 12-byte signature without its NUL, on purpose),
  `m4a.c` (a signed and an unsigned file offset compared).
- Image: 854,216 bytes, sha256 above, for NOR 0x15000 (it ends at NOR
  0xe58c8); the ELF's stub sector matched the pinned stub and was dropped.
  Core text 848336, data 9976, bss 400100 (k13: 845600, 9976, 400100).
- Module build ID `0x7cf4cf83` (k14: `0x83c0a66f`): every module is
  replaced and the card migrated.
- 498 plugins and 44 codecs: k13's list without Flappy Halloween.
- Card folder `rea\build\russ-ts17-k15-card\.rockbox`: 1259 files:
  k13's list without Flappy Halloween (and its licence), plus three of
  Rockbox's Lua games (boomshine, picross, pixel-painter). Earlier card
  folders lost those to CRLF lists; the tree is LF only now.
- Voice files: k13's Kokoro files (Nicole, Isabella), unchanged. k15's
  voice string lists are byte-identical to the ones they were made from
  (1075 ids each).
- Not built with GCC 15: 14 of 238 Arduboy games (ardulem, ardrivin,
  arduwars, trialsofastarok, blockstacker, starhonor, zuthsrah,
  arduboy1010, armageddon, bangbang, jezzball, solitairegb, rundino,
  rundhalloween), the same as k13. Earlier plans said 23 and Pokitto's
  pzero; counted again, pzero builds (on k13 too).
- `bash tools/ts17/kids/check.sh`: all hooks present; 57 actions allowed,
  131 refused, none new; no new screens; logic test 49 checks, 0 failed.

## Results

### Flash and card move (2027-01-01, 15:34-15:37)

- Download mode found at 15:34:28. Before writing: chip 0x2351; cell
  4157 mV, charger off.
- `rockbox-ts17-russ-k15.bin`, 854,216 bytes at NOR 0x15000 (XIP
  0x10001000): **205 of 209 sectors written and read back** (the other 4
  were the same already), sha256
  `8c58347dc2f9f0b6bca34a0e0e7b9466ff2b0d4b26751448cc2a56e5f9f174db`.
- Watchdog reset; k15 booted at 15:34:43 and showed its USB screen.
- The card came up as G:, labelled JACK (the card of 2026-12-25, TS17
  then; the owner keeps this name and card). The script waits for E:, so
  the card step was started by hand with `CARD=/g`.
- Old folder kept whole as `.rockbox-before-20270101-153609`.
- Card: **1259 files copied; direct verify 1259 of 1259.** Kept:
  `config.cfg`, `.resume.cfg`, `.playlist_control`, `rtc.dat`,
  `kids_config.cfg`, `.kids_resume.cfg`, `kids/`.
- `cardmigrate.sh` left some of the player's own files behind:
  `bluetooth.dat` (pairings), `playername.txt`, the clock's and
  stopwatch's settings, the 2048 game and scores. Copied over by hand
  before the unplug (direct verify 6 of 6); the script keeps them now.
- The golden `kids/default.cfg` is the 19:00 one now; the player's own
  bedtime (`kids/state.cfg`) stays at 20:00 to 06:30.

### Checks (2027-01-01)

The owner reports that all checks pass (sections 1 to 5), given as one
result, without notes on single items. Not among the checks, so not
confirmed on hardware: that an unpaired device is refused, and that an
absent headset is no longer called after 5 minutes.
