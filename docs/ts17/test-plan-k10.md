# k10 test plan: your k9 notes addressed

k10 is k9 with the changes from your k9 tests. The k9 notes and what came
of each are in `test-plan-k9.md` under "Results". Only what changed is
tested here; everything you validated on k9 should still work.

## 0. Flash and move the card (a few minutes)

The module ID changed again, so every codec and plugin is replaced. As
for k9, the old `.rockbox` is kept whole as `E:\.rockbox-before-<date>`,
and your settings, resume point and playlist carry over.

1. Plug the player into the PC. On the USB screen hold **on/off for 3 s**
   (download mode; the screen goes dark).
2. Tell Claude "it's in download mode". Or run it yourself in Git Bash:
   ```
   cd /c/Users/russ/Documents/Projects/rockbox-russ/tools/ts17
   bash flashmigrate.sh /c/Users/russ/Documents/Projects/rea/build/russ-ts17/rockbox-ts17-russ-k10.bin \
       /c/Users/russ/Documents/Projects/rea/build/russ-ts17-k10-card/.rockbox
   ```
3. When it says done: unplug, turn the player off (hold on/off 2 s), then
   on again.

**Going back to k9:** enter download mode as in step 1, then flash
`rea\build\russ-ts17\rockbox-ts17-russ-k9.bin` with
`bash flashwatch.sh <that file>`. On the PC, rename `E:\.rockbox` to
`E:\.rockbox-k10` and the newest `E:\.rockbox-before-<date>` back to
`E:\.rockbox`.

Housekeeping: once k10 is fine you can delete the older
`E:\.rockbox-before-*` folders (about 80 MB each).

## 1. Start-up

- [ ] **No welcome screen**: after the logo, straight to the menus (and no
      "welcome" in Plugins > Applications).
- [ ] **Headphones in at power-on: no noise while the logo shows.** At most
      a soft click when the output switches on.
      If there's still noise: main menu > System > Debug (Keep Out!) > CPU
      frequency, headphones in. M boosts to 128 MHz, Back drops to 96 MHz,
      previous leaves. Say whether the noise comes with 128 MHz.
- [ ] Music still sounds right (the output now powers up in a different
      order): play a track at your usual volume.

## 2. Keys

- [ ] **Now Playing: tap on/off: the screen goes off.** Music keeps
      playing. Tap on/off again: the screen comes back and nothing else
      happens.
- [ ] **In the menus, music playing, screen off** (wait for it to go dark,
      or use on/off on Now Playing first, then M to the menu):
      - next skips to the next track and lights the screen;
      - previous goes to the previous track;
      - play/pause pauses (the screen lights).
      None of them moves in the menu. Holding them does nothing more.
- [ ] Same, **paused** with the screen off: play/pause resumes.
- [ ] Screen off **on Now Playing**: previous/next/play act as before
      (hold next still seeks).
- [ ] Screen lit, in menus: previous/next/play/pause work the menu as
      before (back, open).
- [ ] Nothing loaded (stopped), screen off: a key only lights the screen.
- [ ] Hold next in a list still opens the quickscreen (the only way to it
      now).

## 3. Keyclick

- [ ] Settings > General Settings > System > Keyclick > Keyclick: Weak,
      Moderate and Strong are each a bit quieter than on k9.
- [ ] **No clicks on Now Playing** (skip, volume, on/off), screen on or
      off, and none on the FM radio screen. Menus, lists and the keyboard
      still click.

## 4. Database

- [x] Settings > General Settings > Database > **Initialize Now**: it
      stops playback and builds in the foreground, as on k8, then the
      Database browser works **without a reboot**. The folder count should
      be your music folders, not thousands. This result is what upstream
      PR jaydens-tasty-slop/rockbox#35 waits for before it leaves draft.
      With this mode, Database > Export and Import, the Auto-Resume
      settings menu and PictureFlow's database links are gone, as on the
      YP3 and on k8.

## 5. USB

- [ ] Plugged in, the drive shows up. In Explorer right-click the drive >
      **Eject**: the player leaves the USB screen for its menus and keeps
      charging. Windows plays its disconnect then connect sounds (the
      player stays attached as a charging device). To get the drive again,
      unplug and plug in.
- [ ] Holding play/pause 3 s and charge-only mode behave as on k9 (the
      sounds are expected; see k9 results).

## 6. FM radio

- [ ] Radio > hold play/pause (FM Radio Menu) > **Auto-Scan Presets**: the
      screen stays lit for the whole scan.
- [ ] Save the presets: FM Radio Menu > **Save Preset List**. A name
      screen appears (`/.rockbox/fmpresets/preset01.fmr`); hold play/pause
      to accept. If it still fails, the message now shows the file and an
      error number. **Write both down** and tell Claude.

## 7. Voice (after the Kokoro voice files are on the card)

- [ ] Settings > General Settings > Voice > Voice Menus: On. Menus are
      spoken by Kokoro's Nicole (US English, your language) instead of
      Zira. With Settings > General Settings > Language set to English
      (UK), it's Isabella. Then set Voice Menus back to Off if you don't
      want it.
- [ ] FM radio with voice on: a frequency is spoken as the number only
      ("eighty seven point five"), with no "megahertz".

## 8. Clock

- [ ] Nothing to do unless the clock is ever lost. If it is, it starts at
      1 Jan 2027, not 2000. Your set time carries over the flash, as on k9.

## Not changed (your notes)

- Writing to the player at 3.3-3.5 MB/s against k8's 5-5.5: deferred, as
  you said (card writes, later).
- Battery: the level shown comes from upstream's table, measured on a
  TS17 over a 27 h run (k8's was a guess borrowed from the YP3). The top
  10 % spans 4.18 V down to 4.05 V, so the first notch goes quickly.
- CPU 96 MHz: the normal speed; it boosts to 128 MHz while busy (start-up,
  heavy codecs, scans). System > Debug (Keep Out!) > CPU frequency shows
  the current speed.
- Windows sounds with charge-only: expected. The player connects as a
  charging device so the PC gives it 500 mA.
- Bluetooth: for you to test later.

## Build (2026-12-18, 11:51)

- Source: rockbox-russ master, k9 plus the k10 commits (`git log`).
- Configured as k9 (`--target=ts17 --ram=4 --type=N`,
  `TS17_RECOVERY_WATCHDOG`), Arm GNU 15.2, build folder `rea\build\russ-ts17`.
- Image: `rea\build\russ-ts17\rockbox-ts17-russ-k10.bin`, 843248 bytes,
  sha256 6990098b272f778d45e668be9b33284430ed17250ba1da7b955f82044425aaed,
  for NOR 0x15000; the ELF's stub sector matched the pinned stub and was
  dropped. Core text 837456, data 9888, bss 330148.
- Module build ID 0x2c947bfd (k9: 0xbcfdfa29), so every module is replaced.
- Card folder `rea\build\russ-ts17-k10-card\.rockbox`: 1256 files (k9's,
  minus the welcome plugin), 499 plugins, 44 codecs, voice files for
  English and US English in Windows' Zira voice for now. The Kokoro voice
  you pick replaces them by a copy to the card. The card tar comes from
  `tools/ts17/fulltar.sh`, because `make fulltar` stops at the C++ games.
- Card move (`cardmigrate.sh`) now also keeps `rtc.dat` (the clock's state
  and rate), bookmarks, the database, and FM and recording presets.
- Not built with GCC 15, as for k9: 23 Arduboy games and Pokitto's pzero.

## Results

Flash and card move, 2026-12-18 12:00 (flashmigrate.sh):

- 206 of 206 sectors written and read back at NOR 0x15000; the sha256
  matches the build. Cell 4223 mV.
- k10 was on the USB screen 4 s after the reset and moved the card: 1256
  files copied and verified by hash. Carried over: config.cfg,
  .resume.cfg, .playlist_control, rtc.dat and the k9 database (11 .tcd
  files). k9's folder is now `E:\.rockbox-before-20261218-120019`.
- FM presets clue: k9 had made `/.rockbox/fmpresets` (a valid directory,
  short name FMPRES~1) but no file in it, so mkdir worked and the save's
  creat() failed. Rockbox created `/Recordings` and a file in it fine.
  k10's message gives the errno.
- Voice files, 12:22: the Zira ones were replaced on the card (and in the
  staged folder) by Kokoro's, made for k10's string set. US English is
  af_nicole, UK English bf_isabella: 1006 of 1006 clips each, about 9 min
  per language with 16 runs at once. All six files were checked by hash
  on the card.

Your tests (2026-12-18):

- Database (section 4): works. Initialize Now built and the Database
  browser worked without a reboot. You then marked upstream PR
  jaydens-tasty-slop/rockbox#35 ready for review, and its Testing
  paragraph now gives this result.
- The rest: (to fill in)
