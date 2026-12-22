# k12 test plan: upstream's latest, the full database, and k10's open checks

k12 is k11 with three changes:

1. **Upstream's 25 commits up to 2026-12-18** (jaydens-tasty-slop/rockbox
   `10c0a1e1eb`). For the TS17 these matter:
   - **The key ladder's pad is set at every start.** Six keys (previous,
     play/pause, M, next, Back, Vol-) reach the chip only while an
     always-on pad has a certain setting. It keeps that setting while the
     player is off, and until now only stock firmware set it. A TS17 whose
     pad had been reset lost all six keys, in the boot ROM, the rescue stub
     and Rockbox, until stock ran once. Rockbox now sets it at every start.
   - **Random Folder Advance on a big card**: the plugin read past its
     buffer when the folder list was long. It now reads the list as it
     goes, and says when the list is too long to edit.
   - The rest doesn't change our TS17: the YP3 family's fixes, the
     low-memory database's (k12 no longer uses that mode), the dev shell
     (dev builds only) and plugin help texts that name the YP3-V's keys.
2. **The full database again** (your call, 2026-12-21): Export/Import
   Modifications, Automatic Resume and PictureFlow's database link come
   back. The price: after Initialize Now or Update Now, the database is
   ready only after a reboot (as on upstream's TS17 and on k9).
3. A one-line keymap change for upstream's new key-name question (nothing
   visible).

This plan also carries **every k10 check that was never ticked**, and the
open items from the agenda that can be checked on this build. Tick what you
can; skip what you can't; tell Claude what you saw.

Every path starts at the **main menu** (Files, Database, Now Playing or
Resume Playback, Settings, FM Radio, Playlists, Plugins, System,
Shortcuts): hold previous in any list, or tap M on Now Playing. Labels
are as the player shows them in English (US); checked against the code
on 2026-12-21.

Images (built from branch `k12-upstream-sync`, 2026-12-21):

| | |
|---|---|
| Image | `rea\build\russ-ts17-k12\rockbox-ts17-russ-k12.bin` |
| sha256 | `ecf2d971b8e4e14e52feed1429a2b19784bc7c3dc85b775944073871967bde62` |
| Module ID | `0x47341c88` (k11: `0x2c947bfd`) |
| Card folder | `rea\build\russ-ts17-k12-card\.rockbox` |

## 0. Flash and move the card (Claude does it, a few minutes)

The module ID changed, so every codec and plugin is replaced. The old
`.rockbox` is kept whole as `E:\.rockbox-before-<date>`; your settings,
resume point, playlist, clock state, bookmarks, database and presets carry
over.

1. Plug the player into the PC. On the USB screen hold **on/off for 3 s**
   (download mode; the screen goes dark).
2. Tell Claude "it's in download mode". Claude runs, from the main
   checkout's `tools\ts17`:
   `bash flashmigrate.sh .../russ-ts17-k12/rockbox-ts17-russ-k12.bin .../russ-ts17-k12-card/.rockbox`
3. When Claude says it's done: unplug, turn the player off (hold on/off
   2 s), then on again.

**Going back to k11** if something is badly wrong: download mode as in
step 1, then Claude flashes `rea\build\russ-ts17-k11\rockbox-ts17-russ-k11.bin`
(`bash flashwatch.sh <that file>`). On the PC, rename `E:\.rockbox` to
`E:\.rockbox-k12` and the newest `E:\.rockbox-before-<date>` back to
`E:\.rockbox`. The database files are the same format in both builds.

## 1. Settings these tests assume

Your card kept the settings the upstream test image (u1) left on
2026-12-19, so some could differ from this fork's defaults. Claude read
`config.cfg` after the move (2026-12-21, 18:50): all four below are
already as the tests assume, so there is nothing to change here. The other
settings on the card are listed under Results.

- [x] Settings > General Settings > Display > LCD Settings > **First
      Buttonpress Enables Backlight Only**: When Not Playing (the fork's
      default; section 4.2 assumes it).
- [x] Settings > General Settings > System > Keyclick > **Keyclick**: on
      at a level you like (section 4.3 needs it on). On the card: Weak
      (95 %).
- [x] Settings > General Settings > Voice > **Voice Menus**: Off, unless
      you want it (section 4.6 switches it on for a moment).
- [x] Settings > General Settings > **Language**: English (US).

## 2. Upstream's changes

### 2.1 Keys after a cold start (the ladder fix)

The failure it fixes can't be produced on purpose, so this only checks
nothing broke.

- [ ] Hold on/off 2 s (off), wait 10 s, press on/off. In the menus each
      key does its job: previous, play/pause, M, next, Back, Vol- (the six
      ladder keys), Vol+ and on/off.
- [ ] Do it once more after the player has been off for an hour or more.

### 2.2 Back at power-on (optional, at the PC)

On this unit Back at power-on has never reached download mode (on/off
does). The ladder fix touches the same keys at start-up, so it may or may
not change this. Harmless either way.

1. Player off, USB cable in the PC but not in the player.
2. Press on/off and let go, then at once **hold Back**, plug the cable in
   within about 2 s, and keep holding Back about 5 s more.
- [ ] Screen stays dark (download mode): tell Claude, who starts the
      player again from the PC (`lark.exe boot`).
- [x] Or Rockbox starts as normal (the USB screen): as before, nothing to
      do. **2026-12-21: still no download mode with Back; you don't need
      it (on/off 3 s on the USB screen does it). Noted, not pursued.**

### 2.3 Random Folder Advance

What it is: a plugin that keeps a list of every folder on the card
(`/.rockbox/folder_advance_list.dat`). With the list you can play all
your music **folder by folder in a random folder order** (each folder's
tracks stay in their own order: albums play whole, the album order is
shuffled), or let playback jump to a random folder when a folder ends.
The scan lists every folder but `/.rockbox`, music or not (the
`.rockbox-before-<date>` backups too); folders without music add nothing
when played. To list only your music, put a text file
`/.rockbox/folder_advance_dir.txt` on the card with the one line `/Music`
(a line `-/Some/Folder` leaves that folder out), then Scan Folders again.

Main menu > Plugins > Applications > **random_folder_advance_config**
(its menu: Play Shuffled, Scan Folders, Edit, Export to Text File, Import
from Text File, Quit):

- [ ] **Scan Folders**: it ends with "Done: N folders" (or "N folders, M
      not scanned (too deep)"). Note N.
- [ ] **Play Shuffled**: it replaces the current playlist (if you changed
      that playlist, it may ask first: play/pause is Yes). Now Playing
      starts with the folders in a random order. If the list is
      too long, it says "Too many folders: N (room for M)" instead of
      crashing. Note which.
- [ ] **Edit**: the folder list opens, or "Too many folders: N (room for
      M)". **Leave with previous** (tapped). Don't press play/pause or
      next on a folder: that takes it off the list. If it asks "Save
      Changes?", pick Ignore Changes.
- [ ] **Export to Text File**: "Done" (it writes
      `/.rockbox/folder_advance_list.txt`, the list as text).
- [ ] (Optional) Main menu > Settings > Playback Settings >
      **Auto-Change Directory**: Random. At the end of a folder, playback
      moves on to a random folder from the list. Set it back to No if you
      don't want it.

## 3. The full database

Your card's database from k11 carries over (same format). Build it again
anyway, to test this mode's path.

The database's own menu is **Main menu > Settings > General Settings >
Database**: Auto Update, Initialize Now, Update Now, Gather Runtime Data,
Export Modifications, Import Modifications, Select directories to scan. A
shortcut to the same menu: in the main menu, highlight **Database** and
**hold play/pause**. **Initialize Now** builds it from nothing; **Update
Now** only adds new and changed files and drops removed ones.

- [ ] Main menu > Settings > General Settings > Database > **Initialize
      Now**: it says "Updating in background", and the menus stay usable
      while it scans. The scan also walks `/.rockbox` now (slower than on
      k10-k11).
- [ ] Main menu > **Database**: while it builds it shows "Building
      database... N found (OFF to return)" (tap on/off or previous to go
      back; the build goes on), then **"Please reboot to enable"**. Reboot
      (hold on/off 2 s, then on). Note how long the scan took.
- [ ] At the start after that reboot, a question **"Database is not
      ready / Update Now"** counts down 5 s: press **play/pause** (Yes) or
      just wait. Any other key is No and leaves the database unbuilt until
      the next start. Then "Committing database [n/m]" for a while.
- [ ] Main menu > **Database** opens the browser: Artist, Album, Genre
      etc. list your music, and a track plays.
- [ ] **PictureFlow from the database**: Main menu > Database > Album >
      highlight an album > **hold play/pause** (Context Menu) >
      **PictureFlow**: it opens at that album. (Also Main menu > Plugins >
      Demos > pictureflow.)
- [ ] **Automatic Resume**: Main menu > Settings > General Settings >
      **Automatic Resume** > Automatic Resume: Yes. Play a long track for a
      minute, skip to the next track, then at once press previous (within
      3 s, or previous restarts the new track): the first track continues
      where you left it, not from the start.
- [ ] Main menu > Settings > General Settings > Database > **Export
      Modifications** and **Import Modifications** finish without an
      error.
- [ ] (Optional) Copy a new album to the card, then Main menu > Settings >
      General Settings > Database > **Update Now**; reboot when it says,
      and answer the question at the start as above: the album shows up.

## 4. k10's checks never ticked

From `test-plan-k10.md` ("The rest: to fill in"). Nothing here changed
since k10; k12 is the first build these get recorded on.

### 4.1 Start-up

- [ ] **No welcome screen**: after the logo, straight to the menus (and no
      "welcome" in Plugins > Applications).
- [ ] **Headphones in at power-on: no noise while the logo shows.** At
      most a soft click when the output switches on. If there's noise:
      main menu > System > Debug (Keep Out!) > CPU frequency, headphones
      in. M boosts to 128 MHz, Back drops to 96 MHz, previous leaves. Say
      whether the noise comes with 128 MHz.
- [ ] Music sounds right at your usual volume.

### 4.2 Keys

- [ ] **Now Playing: tap on/off: the screen goes off.** Music keeps
      playing. Tap on/off again: the screen comes back and nothing else
      happens.
- [ ] **In the menus, music playing, screen off** (wait for it to go dark,
      or tap on/off on Now Playing, then M to the menu):
      - next skips to the next track and lights the screen;
      - previous goes to the previous track;
      - play/pause pauses (the screen lights).

      None of them moves in the menu. Holding them does nothing more.
- [ ] Same, **paused** with the screen off: play/pause resumes.
- [ ] Screen off **on Now Playing**: previous, next and play act as before
      (hold next still seeks).
- [ ] Screen lit, in menus: previous, next and play/pause work the menu as
      before (back, open).
- [ ] Nothing loaded (stopped), screen off: a key only lights the screen.
- [ ] Hold next in a list opens the quickscreen.

### 4.3 Keyclick

- [ ] Settings > General Settings > System > Keyclick > Keyclick: Weak,
      Moderate and Strong each click at a level you're happy with.
- [ ] **No clicks on Now Playing** (skip, volume, on/off), screen on or
      off, and none on the FM radio screen. Menus, lists and the keyboard
      still click.

### 4.4 USB

- [ ] Plugged in, the drive shows up. In Explorer right-click the drive >
      **Eject**: the player leaves the USB screen for its menus and keeps
      charging. Windows plays its disconnect and connect sounds (the player
      stays attached as a charging device). To get the drive again, unplug
      and plug in.
- [ ] On the USB screen, holding play/pause 3 s switches to charge only,
      as on k9.

### 4.5 FM radio

- [ ] Main menu > FM Radio > hold play/pause (FM Radio Menu) >
      **Auto-Scan Presets**: the screen stays lit for the whole scan.
- [ ] FM Radio Menu > **Save Preset List**. A name screen appears
      (`/.rockbox/fmpresets/preset01.fmr`); hold play/pause to accept. If
      it fails, the message shows the file and an error number: **write
      both down** (or take a photo) for Claude. This is the open "presets
      don't save" problem.

### 4.6 Voice

- [ ] Settings > General Settings > Voice > Voice Menus: On. Menus are
      spoken by Nicole (US English). With Settings > General Settings >
      Language set to English (UK), it's Isabella. Set the language back to
      English (US), and Voice Menus back to Off if you don't want it.
- [ ] FM radio with voice on: a frequency is spoken as the number only
      ("eighty seven point five"), with no "megahertz".

### 4.7 Clock

- [ ] Your set time carried over the flash. (If the clock is ever lost, it
      starts at 1 Jan 2027, not 2000.)

## 5. Other open items you can check on k12

- [ ] **Bluetooth audio** (upstream's, never tried here): Settings >
      Bluetooth > select "Bluetooth: Off" (it turns on) > **Scan and
      Connect** > pick your headphones (put them in pairing mode first).
      Music plays through them; volume works; Settings > Bluetooth >
      **Disconnect** brings it back to the wired output. Note anything
      odd (drop-outs, pops, battery level shown).
- [ ] **Clock drift**: Settings > Time & Date > Set Time/Date shows the
      player's time. **Leave with on/off tapped** (or hold previous): that
      changes nothing. Back would lower the highlighted number, and
      play/pause saves what is shown. Note the difference
      to your phone today, and again in 3 days or more.
- [ ] (Optional, long) **Battery runtime**: from a full charge, play music
      until the player turns itself off. Note the hours.
- [ ] (Optional; you had deferred these) **Pitch**: Now Playing > hold
      play/pause (Context Menu) > Pitch. **Timestretch**: Settings > Sound
      Settings > Timestretch: On. **Cuesheets**: Settings > Playback
      Settings > Cuesheet Support: Yes, then play an album with a `.cue`
      file.
- [ ] While you listen: note it if the **faint low pop** (every 10-30 s,
      heard once on k8) comes back.
- [ ] (Your call, for your son's ears) Settings > Sound Settings >
      **Maximum Volume Limit**: the volume can't go above it.

## Not in k12 (still open)

- **Keylock**: the TS17 keymap has no lock action yet.
- **23 Arduboy games and Pokitto's pzero**: C++ that GCC 15 can't build
  (upstream's CI uses GCC 10.3).
- **USB writes to the player at 4.3 MB/s** (k8: 5-5.5): unchanged; the plan
  is in `usb-performance.md`. USB OUT DMA stays off.

## Build (2026-12-21)

- Source: branch `k12-upstream-sync`: k11 (rockbox-russ master
  `5101b14c76`), then `ts17: the full database again, without
  TAGCACHE_LOWMEM (k12)`, the merge of upstream `10c0a1e1eb` and
  `keymap-ts17: answer upstream's KEY_TEXT_MENU`.
- Configured as k9-k11 (`--target=ts17 --ram=4 --type=N`,
  `TS17_RECOVERY_WATCHDOG`), Arm GNU 15.2, fresh build folder
  `rea\build\russ-ts17-k12`. No warnings outside the plugins.
- Image: `rea\build\russ-ts17-k12\rockbox-ts17-russ-k12.bin`, 845888
  bytes, sha256 above, for NOR 0x15000; the ELF's stub sector matched the
  pinned stub and was dropped. Core text 840056, data 9928, bss 398564.
- Module build ID `0x47341c88` (k11: `0x2c947bfd`): every module is
  replaced and the card migrated.
- Card folder `rea\build\russ-ts17-k12-card\.rockbox`: 1256 files, the
  same list as k10's card; 499 plugins, 44 codecs.
- Voice files: k10's Kokoro files (Nicole, Isabella), unchanged. k12's
  voice string lists (`genlang -o` for English and US English) are
  byte-identical to the ones they were made from (1052 ids each):
  upstream's one new phrase is the YP3's only, and the database mode
  isn't a language feature.
- Not built with GCC 15, as before: 23 Arduboy games and Pokitto's pzero.
- An earlier test merge kept `TAGCACHE_LOWMEM` and failed to compile:
  upstream's "Database full" splash uses a phrase that exists only for the
  YP3. Dropping the mode removed that need (no change to `english.lang`
  beyond upstream's).

## Results

### Flash and card move (2026-12-21, 18:49-18:50)

- The first wait (started 15:19) gave up after 2 h without seeing download
  mode; nothing was written then. The second found download mode at
  18:49:13.
- Before writing: chip 0x2351; cell 4200 mV, charger off.
- `rockbox-ts17-russ-k12.bin`, 845,888 bytes at NOR 0x15000 (XIP
  0x10001000): **206 of 207 sectors written and read back**, sha256
  `ecf2d971b8e4e14e52feed1429a2b19784bc7c3dc85b775944073871967bde62`.
- Watchdog reset; k12 booted at 18:49:29 and the card (E:) mounted at
  18:49:33.
- Old folder kept whole as `E:\.rockbox-before-20261221-184936`.
- Card: **1256 files copied; verify 1256 match, 0 differ, 0 only on the
  card.** Kept from k11: `config.cfg`, `.resume.cfg`, `.playlist_control`,
  `rtc.dat` and the database files (`database_0`-`8`, `_12`, `_idx.tcd`).

### Settings on the card after the move

`config.cfg` lists only these; everything else is at k12's default, which
includes First Buttonpress When Not Playing, Voice Menus off and no
backdrop.

| Setting | On the card | k12's default |
|---|---|---|
| Volume | -16 dB | -40 dB at first start |
| Bluetooth output volume | -40 dB | (used only with Bluetooth) |
| Brightness | 7 | 6 |
| Pause on headphone unplug | Pause and Resume | Off |
| Keyclick | Weak (95 %) | Off |
| Language | English (US) | the built-in English (UK) |

### Checks

- 2.2 Back at power-on (2026-12-21): **Rockbox started as normal, no
  download mode**, as on k9-k11. Upstream's ladder fix didn't change it.
  The owner doesn't need it (on/off 3 s on the USB screen works); noted,
  not pursued.
- Plan corrected the same day, before the checks: two key instructions
  were wrong for this keymap (Random Folder Advance's Edit list and the
  clock screen are left with previous or on/off, not Back, which moves
  down or lowers a number), and the database step after the reboot now
  names the 5 s "Database is not ready / Update Now" question.

(the rest to fill in)
