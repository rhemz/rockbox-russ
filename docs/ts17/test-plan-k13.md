# k13 test plan: kids mode

k13 is k12 plus **kids mode**: a player can be made a kid's player, locked
to a short main menu and a few plugins until a parent enters a PIN. What it
allows and why: [kids-mode.md](kids-mode.md). Nothing else changed since
k12; k12's open checks stay in [test-plan-k12.md](test-plan-k12.md).

A player that never turns kids mode on should behave exactly as k12. The
one visible difference is a new menu, Settings > Kids Mode.

Keys: the ring is M (top), previous (left), next (right), Back (bottom),
play/pause (centre); Vol+, Vol- and on/off are separate. Every path starts
at the **main menu**: hold previous in any list, or tap M on Now Playing.
Labels are as the player shows them in English (US); checked against the
code on 2026-12-24.

Images (built from branch `claude/rockbox-kids-mode-4b9732`, 2026-12-24):

| | |
|---|---|
| Image | `rea\build\russ-ts17-k13\rockbox-ts17-russ-k13.bin` |
| sha256 | `8fcec431e4af2b3f53d04f4db2d40b6a104f43c1e92f52858f792d514bb11fc9` |
| Module ID | `0x83c0a66f` (k12: `0x47341c88`) |
| Card folder | `rea\build\russ-ts17-k13-card\.rockbox` |

**Not flashed yet.** Nothing in this plan has run on the player: the code
compiles without warnings and `tools/ts17/kids/check.sh` passes, and that
is all that is known. Flashing and every check below wait for your "go".

## 0. Flash and move the card (Claude does it, a few minutes)

The module ID changed (new strings), so every codec and plugin is
replaced. The old `.rockbox` is kept whole as `E:\.rockbox-before-<date>`;
your settings, resume point, playlist, clock state, bookmarks, database
and presets carry over. The image goes to NOR 0x15000 through the dev
loop, inside fw0_sys, as every build.

1. Plug the player into the PC. On the USB screen hold **on/off for 3 s**
   (download mode; the screen goes dark).
2. Tell Claude "it's in download mode". Claude runs, from `tools\ts17`:
   `bash flashmigrate.sh .../russ-ts17-k13/rockbox-ts17-russ-k13.bin .../russ-ts17-k13-card/.rockbox`
3. When Claude says it's done: unplug, turn the player off (hold on/off
   2 s), then on again.

Later flashes of a player that is a kid's player: the new firmware
starts locked and a locked player is charge-only, so when the script
waits for the card, open a parent session (section 4) and replug.

**Going back to k12** if something is badly wrong: download mode as in
step 1, then Claude flashes
`rea\build\russ-ts17-k12\rockbox-ts17-russ-k12.bin` (`bash flashwatch.sh
<that file>`). On the PC, rename `E:\.rockbox` to `E:\.rockbox-k13` and
the newest `E:\.rockbox-before-<date>` back to `E:\.rockbox`.

## 1. Before kids mode is on: nothing changed

- [ ] The main menu has its usual items (Files, Database, Now Playing or
      Resume Playback, Settings, FM Radio, Playlists, Plugins, System,
      Shortcuts), and your settings, resume point and volume are as you
      left them on k12.
- [ ] In a list, hold play/pause: the context menu opens. Hold next: the
      quickscreen opens. (Both stay for a normal player.)
- [ ] On the main menu hold Vol+, then play/pause as well, 3 s: nothing
      happens beyond the volume going up a step or two (no PIN prompt on a
      normal player).
- [ ] Settings > **Kids Mode** is there, between Main Menu and Manage
      Settings. It lists: Turn On Kids Mode, Change PIN, Allowed Plugins,
      Add or Remove Plugin, Bedtime Lock, Bedtime Start, Bedtime End,
      Reset Kids Mode to Defaults. (Lock Now shows only on a kid's
      player.)
- [ ] Settings > Kids Mode > **Allowed Plugins**: 2048, clock, stopwatch,
      countdown_timer, lamp, starfield. Leave with previous (play/pause on
      one would take it off the list).
- [ ] Set the clock if it isn't right (Settings > Time & Date > Set Time/
      Date): bedtime follows it.

## 2. Turn kids mode on

Pick a PIN of four ring keys first, and note your current volume.

- [ ] Settings > Kids Mode > **Turn On Kids Mode**: "New PIN: 4 ring
      keys" with four dashes. Each ring key turns a dash into a star.
      After four: "Repeat PIN". Enter it again.
- [ ] "Restarting" shows and the player restarts by itself (dark 2-3 s).
      If it only turns off, turn it on, and tell Claude.
- [ ] It starts at a main menu of exactly six items, in this order:
      **Files, Now Playing (or Resume Playback), Recording, FM Radio,
      Bluetooth, Plugins**.
- [ ] The volume is -40 dB (the golden setting), not what you noted.
- [ ] Wrong repeat: (later, with Change PIN) entering a different second
      PIN shows "Wrong PIN" and keeps the old one.

## 3. The locked player

Menus and lists:

- [ ] Hold play/pause on a main menu item, and on a file in Files: no
      context menu.
- [ ] Hold next in a list: no quickscreen.
- [ ] Hold previous inside Files: back to the six-item main menu.
- [ ] On/off tapped in a list: Now Playing (when a track is loaded).

Files:

- [ ] Files shows folders, music and playlists only: no `.rockbox`, no
      text, picture or settings files, even in a folder that has some.
- [ ] Play a track from Files. Play a playlist file, if the card has one.

Now Playing:

- [ ] Play/pause, previous, next, held previous and next (seek), Vol+ and
      Vol- work. M goes to the main menu, Back to Files, hold Back stops.
- [ ] Hold Vol+: the volume stops at **-2 dB** (the player alone goes to
      0).
- [ ] Hold play/pause: a menu titled Playback Settings with **Shuffle**
      and **Repeat** only. Change Repeat, leave with previous: back on Now
      Playing, music still playing.
- [ ] Hold M: nothing (no playlist view).
- [ ] On/off: the screen goes dark; on/off again lights it.

FM Radio:

- [ ] Main menu > FM Radio: previous and next tune, play/pause mutes, M
      opens the presets if there are any, Vol+ and Vol- work, Back leaves
      with the radio on.
- [ ] Hold play/pause: nothing (no radio menu).

Recording:

- [ ] Main menu > Recording: play/pause starts and pauses a recording;
      hold previous leaves.
- [ ] Hold play/pause: nothing (no recording settings).
- [ ] The new recording shows in Files and plays.

Bluetooth:

- [ ] Main menu > Bluetooth shows Bluetooth: Off (or On), and when on:
      the status, Paired Devices and (connected) Disconnect. **No** Scan
      and Connect and **no** Auto-Connect.
- [ ] If a device is paired: Paired Devices > the device connects at
      once, with no Connect/Forget choice. (Bluetooth audio itself is
      still untested on this fork; say what you see.)

Plugins:

- [ ] Main menu > Plugins: one list of six (2048, clock, stopwatch,
      countdown_timer, lamp, starfield), no Games/Applications/Demos.
- [ ] Start 2048, play, leave: back in the list of six. Start one more.

Power:

- [ ] Leave the player idle and not playing for 5 minutes: it turns
      itself off.
- [ ] Turn it on: the six-item menu again, and Resume Playback resumes.

## 4. The PIN and the parent session

- [ ] On the main menu, hold **Vol+, then play/pause as well, 2 s**
      (Vol+ first): "Parent PIN" with four dashes. The volume may rise a
      step before play/pause joins, never past the cap.
- [ ] Wait 10 s without a key: the prompt closes, still locked.
- [ ] Open it again and tap on/off: it closes, still locked.
- [ ] Enter a wrong PIN: "Wrong PIN", still locked. After the third wrong
      one, the hold does nothing for a minute; after that it asks again.
- [ ] Enter the right PIN: "Parent mode until power off", and the main
      menu is your full one, Settings included.
- [ ] Do the hold from Now Playing and from inside Files too (lock again
      first, see below): each ends on the full main menu.
- [ ] In the parent session, context menus and the quickscreen work
      again, and Plugins shows Games, Applications and Demos.
- [ ] Settings > Kids Mode > **Lock Now**: "Kids Mode" shows and the main
      menu is the six items again.
- [ ] Open a parent session, turn the player off and on: it starts
      locked.
- [ ] Settings > Kids Mode > **Change PIN** (in a parent session): set a
      new one, "PIN Set". Lock, then check the old PIN fails and the new
      one works.

## 5. The plugin list (in a parent session)

- [ ] Settings > Kids Mode > **Add or Remove Plugin**: a browser on the
      plugin folders. games > snake: "Added: snake". Leave with previous
      (twice, from inside a folder).
- [ ] Settings > Kids Mode > **Allowed Plugins** now ends with snake.
      Play/pause on lamp: "Removed: lamp".
- [ ] Lock Now. Main menu > Plugins: snake is there and starts; lamp is
      gone.

## 6. Bedtime (in a parent session, then locked)

- [ ] Settings > Kids Mode > **Bedtime Start**: M and Back change it in
      15 minute steps. Set Start a little before the time the player's
      clock shows now, and **Bedtime End** well after it. Bedtime Lock:
      Yes.
- [ ] Lock Now. Main menu > Plugins: "Plugins are closed until morning",
      and you are back on the main menu.
- [ ] Files, Now Playing and FM Radio still work.
- [ ] Parent session: Plugins works for you (Games, Applications, Demos).
- [ ] Put bedtime back to what you want (golden: 19:30 to 07:00).

## 7. USB

- [ ] Locked, plug into the PC: no USB screen, no drive on the PC; the
      player keeps working and charges.
- [ ] Unplug. Hold play/pause (or any ring key) while plugging in: still
      no drive.
- [ ] Unplug. Open a parent session, plug in: the USB screen and the
      drive, as on k12. On the card, `.rockbox\kids\state.cfg` and
      `.rockbox\kids_config.cfg` exist; `state.cfg` has your PIN as
      letters.

## 8. Reset, turning off, a forgotten PIN

- [ ] Parent session > Settings > Kids Mode > **Reset Kids Mode to
      Defaults** > play/pause for yes: "Restarting"; the player comes
      back locked with the volume at -40 dB, the six golden plugins (lamp
      back, snake gone) and bedtime 19:30 to 07:00. The PIN is unchanged.
- [ ] Parent session > Settings > Kids Mode > **Turn Off Kids Mode** >
      yes: restarts as your normal player, with your own settings, volume
      and full main menu, and the 2 s hold does nothing.
- [ ] Turn On Kids Mode again: no PIN question this time (it kept the
      PIN); it restarts locked, with the kid's settings as they were.
- [ ] Forgotten PIN, if you want to see it work: turn the player off,
      put the microSD in a card reader, delete
      `.rockbox\kids\state.cfg`, put it back: the player starts as a
      normal player. Turn On Kids Mode asks for a new PIN.

## 9. Things to tell Claude

- [ ] Anything a locked player let you do that isn't in
      [kids-mode.md](kids-mode.md), "What a locked player allows".
- [ ] Anything on that list that didn't work.
- [ ] What your kids should have that the list doesn't (more plugins, the
      playlist view, another volume cap): the golden files in
      `tools/ts17/kids/` and the lists in `apps/kids_mode.c` are meant to
      change.

## k14 (2026-12-26): no music at bedtime

k14 is k13 plus: at bedtime a locked player also closes the `/Music`
folder. Golden defaults changed with it (card file): bedtime 19:00 to
06:30, volume -20 dB at first start, screen off after 60 s. Image
`rea\build\russ-ts17-k13\rockbox-ts17-russ-k14.bin`, 851480 bytes, sha256
`2308f8f7c2f9b16824466c94b71ee5d98c237c7cfbf9bcce1dc447426d95e3c1`; module
ID unchanged (`0x83c0a66f`), so the card stays as it is. Incremental build
in k13's folder; `check.sh` passes.

With bedtime set around the player's current time (section 6), locked:

- [ ] Files does not list Music; Podcasts and Audiobooks are there and
      play.
- [ ] Start a track from Music just before Bedtime Start: it stops within
      a second of bedtime beginning. A podcast playing then goes on.
- [ ] Resume Playback of a Music track during bedtime: it stops at once.
- [ ] In a parent session Music is listed and plays.
- [ ] Outside bedtime Music is back for the kid.

## Not in k13 (still open)

- The PIN hold inside a plugin (leave the plugin first).
- A daily play time limit (not asked for; bedtime only closes Plugins).
- Everything under "Not in k12" in [test-plan-k12.md](test-plan-k12.md).

## Build (2026-12-24)

- Source: branch `claude/rockbox-kids-mode-4b9732`: k12
  (`k12-upstream-sync`, `02944d2e67`), then `kids mode: a player locked
  for a kid, with a parent PIN (k13)` and the docs commits.
- Configured as k9-k12 (`--target=ts17 --ram=4 --type=N`,
  `TS17_RECOVERY_WATCHDOG`), Arm GNU 15.2, fresh build folder
  `rea\build\russ-ts17-k13`. No warnings outside the plugins.
- Image: `rea\build\russ-ts17-k13\rockbox-ts17-russ-k13.bin`, 851304
  bytes, sha256 above, for NOR 0x15000 (it ends at NOR 0xe4d68); the ELF's
  stub sector matched the pinned stub and was dropped. Core text 845424,
  data 9976, bss 400100 (k12: 840056, 9928, 398564).
- Module build ID `0x83c0a66f` (k12: `0x47341c88`): the 23 new strings
  change the language enum, so every module is replaced and the card
  migrated.
- Card folder `rea\build\russ-ts17-k13-card\.rockbox`: 1258 files, k12's
  list plus `kids/default.cfg` and `kids/plugins.default`; 499 plugins,
  44 codecs. Its `kids/default.cfg` was replaced on 2026-12-25 for the
  volume cap of -2 dB (the owner's choice; -25 before). The cap is a card
  file, so the image is the same.
- Voice files: made again for k13's strings with Kokoro (Nicole for US
  English, Isabella for English), no failed clips.
- Not built with GCC 15, as before: 23 Arduboy games and Pokitto's pzero.
- `bash tools/ts17/kids/check.sh`: all hooks present; 57 actions allowed,
  131 refused, none new; no new screens.

## Results

### Flash (2026-12-25, 00:33-00:34)

- Download mode found at 00:33:54. Before writing: chip 0x2351; cell
  4168 mV, charger off.
- `rockbox-ts17-russ-k13.bin`, 851,304 bytes at NOR 0x15000 (XIP
  0x10001000): **208 of 208 sectors written and read back**, sha256
  `8fcec431e4af2b3f53d04f4db2d40b6a104f43c1e92f52858f792d514bb11fc9`.
- Watchdog reset; k13 booted at 00:34:09 and the card (E:) mounted at
  00:34:13.

### Card move (2026-12-25, 00:34-01:15): the card does not keep new data

- The copy to a new `.rockbox` broke off after 16 s: the owner unplugged,
  not knowing files were still being copied. The player then started
  with a half-written folder and showed garbled text (a bad font file).
- Replugged, Windows called the volume dirty ("full repair needed").
  `chkdsk` (read-only) found unrecoverable folders in the new `.rockbox`,
  and in two places the copy never touched: `Podcasts\Who Smarted` and
  one licence folder of the old `.rockbox`. The owner: the damage first
  appeared after a copy from macOS.
- A second, complete copy (1258 files) passed `cardsync.js`'s own
  read-back, yet read from the card itself (`cardverify.js`, past
  Windows' cache) **1254 of 1258 files did not match**.
- Test files: three written to newly allocated space all came back wrong;
  four old files rewritten in place all came back right. So what fails is
  data in the card's free space, not the write path as such, and not
  kids mode. Cause open: the card (real capacity below what it reports?)
  or the addressing of its upper part. About 17.5 GiB was in use.
- Way around, with no new space taken (`cardinplace.js`): the old k12
  folder was renamed back to `.rockbox` and its files rewritten to k13's
  in place (605), 4 in the clusters of files from older folders, 649
  already the same; `kids/` is an old `docs` folder renamed. **Direct
  verify: 1258 of 1258 match.** Settings, resume point, playlist, clock
  state and database are the owner's own, untouched.
- Left on the card: `.rockbox-broken-20261225` and
  `.rockbox-bad-20261225b` (the two failed copies), three
  `kidstest-new-*.bin` test files, the older `.rockbox-before-*` folders
  (one without its `docs`), and the damaged `Who Smarted`. Not repaired:
  the file system is still marked dirty.
- Saved on the PC (`rea\build\card-salvage-20261225`): the old k12
  `.rockbox` whole, Recordings, and of Podcasts: LOL Storytime (372 of
  372 files), Storyland (195 of 270), The Upside Down Story (0 of 126).
  The backup read 9 MB/s, then under 1 MB/s, and was paused. Whether the
  files it read from the card's upper part are sound is not known.
- **Open, before anything else is written to this card:** every write to
  new space may come back wrong, and may be what damaged the two older
  folders. That includes the player's own writes (a settings save, kids
  mode's `state.cfg`). Check the card in a reader, or use another card.

### The old card's verdict, and a new card (2026-12-25)

- In a card reader, with the player out of the way, five new files written
  to the old card all read back wrong. **The card itself is at fault**
  (it does not keep data in its free space); not the player's USB, not
  kids mode. It is retired; nothing more was written to it.
- New card: a 32 GB FAT32 partition (label TS17) the owner made on another
  card. k13's `.rockbox` copied through the player: 1258 files, **direct
  verify 1258 of 1258**. `config.cfg`, `.resume.cfg`, `rtc.dat` and
  Recordings restored from the salvage folder.
- Golden `kids/default.cfg` replaced later that day (volume -20 dB, screen
  off after 60 s, bedtime 20:00 to 06:30): direct verify 2 of 2.

### k14 flash (2026-12-26, 11:14)

- Download mode found at 11:14:20. Before writing: chip 0x2351; cell
  4099 mV, charger off.
- `rockbox-ts17-russ-k14.bin`, 851,480 bytes at NOR 0x15000 (XIP
  0x10001000): **208 of 208 sectors written and read back**, sha256
  `2308f8f7c2f9b16824466c94b71ee5d98c237c7cfbf9bcce1dc447426d95e3c1`.
- Watchdog reset; k14 booted at 11:14:36. Firmware only: the card was not
  touched (same module ID). Its `kids/default.cfg` still says bedtime
  20:00; git and the staged card folder say 19:00.
- Not yet checked by the owner: everything in sections 1 to 9 and the k14
  list above.

### In use (2026-12-26 to 2026-12-31)

- The owner used k14 in kids mode over these days and reported no fault
  ("been testing it a bunch", 2026-12-31). The boxes above are not ticked
  one by one: no item-by-item results were given.

### Checks on the PC (2026-12-31)

- `tools/ts17/kids/logictest.sh` (new): the PIN's form, times of day, the
  bedtime window over midnight and inside a day, an unset clock, what
  counts as Music, and plugin names, taken from `apps/kids_mode.c` as
  they are and run on the PC: 49 checks, none failed.
- `check.sh` now also reads the golden files: every setting named is one
  the code reads, the golden bedtime is the code's own, each golden plugin
  is built by this tree and fits the list. 11 settings, 6 plugins, all
  good; a misspelt setting, a different bedtime and an unknown plugin
  were each tried and each reported.
- Not covered by any test on the PC, only by hand on the player: the key
  filter on each screen, the PIN prompt and its pause after three misses,
  the menus, USB charge-only, the settings files' switch at start.
