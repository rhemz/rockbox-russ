# k9 test plan: first build of rockbox-russ

k9 is upstream's TS17 port (Bluetooth, FM radio with RDS, microphone
recording, 128 MHz, welcome screen, many more plugins) with the owner's
features and preferences from k1-k8 on top (docs/ts17/integration.md).
Build details and results: the "Build" and "Results" sections below.

## 0. Flash and move the card (a few minutes)

The module ID changed, so every codec and plugin on the card is replaced.
The old `.rockbox` is kept whole as `E:\.rockbox-before-<date>`; your
`config.cfg`, resume point and current playlist are carried over.

1. Plug the player into the PC. On the USB screen hold **on/off for 3 s**
   (download mode; the screen goes dark).
2. Tell Claude "it's in download mode", or run it yourself in Git Bash:
   ```
   cd /c/Users/russ/Documents/Projects/rockbox-russ/tools/ts17
   bash flashmigrate.sh /c/Users/russ/Documents/Projects/rea/build/russ-ts17/rockbox-ts17-russ-k9.bin \
       /c/Users/russ/Documents/Projects/rea/build/russ-ts17-k9-card/.rockbox
   ```
   It flashes, boots, waits for E:, moves the card and checks every file
   by hash.
3. When it says done: unplug, then turn the player off (hold on/off 2 s)
   and on again.

**Going back to k8** if something is badly wrong: download mode as in
step 1, flash `rea\build\ts17-everyday\rockbox-ts17-everyday-k8.bin`
(`bash flashwatch.sh <that file>`), then on the PC rename
`E:\.rockbox` to `E:\.rockbox-k9` and `E:\.rockbox-before-<date>` back to
`E:\.rockbox`.

## 1. First start

- [ ] The boot logo shows "Unofficial Build" under it.
- [ ] The first start shows upstream's welcome screen once; its text
      should read "Main menu: hold previous, / or tap M in Now Playing. /
      Tap on/off for Now Playing." (our keymap's words).
- [ ] Menus are in US English, voice menus off (your config).
- [ ] Set the clock again: Settings > Time & Date. (The new clock keeps
      its state in `/.rockbox/rtc.dat`; the old `ts17-clock.bin` is
      unused.)

## 2. Keys: should feel exactly like k8

- [ ] Lists: M/Back move, previous goes back, next or play/pause opens,
      hold play/pause = context menu, **hold previous = main menu**,
      **hold next = quickscreen**, **tap on/off = Now Playing**, Vol+/Vol-
      change the volume.
- [ ] Now Playing: **M tapped = main menu, M held = playlist**, **Back
      tapped = files, Back held = stop**, previous/next skip (held: seek),
      play/pause, Vol+/Vol-, **tap on/off = quickscreen**.
- [ ] On-screen keyboard (e.g. rename a file): Vol+ moves the cursor back,
      Vol- forward; hold previous or tap on/off cancels.
- [ ] With the screen off and nothing playing, the first key only lights
      the screen; while music plays, keys act at once.
- [ ] Holding on/off for 2 s powers off; starting with a long on/off press
      does not power it straight off again.

## 3. Audio

- [ ] MP3, FLAC, Ogg, M4A play; skip and seek.
- [ ] **Unplug the headphones while playing: playback pauses** (Settings >
      Playback Settings > Pause on Headphone Unplug > Pause on Headphone
      Unplug: Pause, your current setting). Plug back in
      and resume.
- [ ] Keyclick (Settings > General Settings > System > Keyclick) at
      Weak/Moderate/Strong sounds as in k8.

## 4. USB

- [ ] Plugged into the PC the card shows up as a drive.
- [ ] **Speed:** copy a big file (100 MB+) from the player to the PC: should
      take about 10 s per 100 MB (k8 speed). Copy one back: about 20 s per
      100 MB. Compare the copies (e.g. `certutil -hashfile <file> SHA256` on
      both).
- [ ] Eject in Windows, unplug: the player goes back to its menus.
- [ ] On the USB screen, **hold play/pause 3 s**: the drive disappears and
      the player charges with its menus back, until unplugged.
- [ ] Settings > General Settings > System > USB > USB Mode = Charge Only;
      plug in: menus stay; hold any key but on/off while plugging in:
      mass storage this time.
- [ ] On the USB screen **hold on/off 3 s**: download mode (dark screen).
      Tell Claude to boot it (lark boot), or unplug and hold on/off ~7 s
      (upstream's notes; not tried on this player).

## 5. New from upstream

- [ ] **FM radio** (main menu > FM Radio, headphones in: they are the
      antenna): previous/next tune one step, held they seek; M opens the
      presets, M held switches scan/preset mode; play/pause mutes, held it
      opens the radio menu; Vol keys change the volume; Back leaves with the
      radio on, Back held turns it off; on/off leaves. RDS text if a
      station sends it.
- [ ] **Recording** (main menu > Recording, the built-in microphone):
      play/pause starts and pauses; previous/next change the selected
      setting, M/Back pick it; M held starts a new file; hold previous or
      on/off leaves. Play the recording back from Files (/Recordings).
- [ ] **Bluetooth** (Settings > Bluetooth): Power on, Scan, connect a
      headset or speaker; play music through it; Disconnect. (Upstream: BT
      gamepads and keyboards don't work yet.)
- [ ] Battery level in the status bar looks plausible.

## 6. Smaller things

- [ ] Settings > Theme Settings > **Set As Backdrop** opens the backdrops
      folder; picking cabbiev2.bmp shows the logo backdrop; Clear Backdrop
      goes back to black.
- [ ] System > Debug (Keep Out!) > **View OS stacks**: readable lines;
      play/pause or next slides a line; any thread near 100 %?
- [ ] Settings > General Settings > Database > Initialize Now: the database
      builds (the old one was not carried over).
- [ ] Plugins: a few games and apps open and quit (on/off or as the game
      says). chip8 and midi have TS17 keys now (midi needs a patch set on
      the card to play).

## Questions for you

1. Keymap: keep ours (as in k8), or try upstream's (M/Back move in Now
   Playing too, on/off tap = home)?
2. Upstream's release adds staged themes for the TS17 and RockGPT's models
   from a release download (yp3-assets-3.tar.xz on its GitHub releases).
   They weren't fetched. Want them?
3. Which upstream suggestions (docs/ts17/upstream-suggestions.md) should be
   sent, and how: upstream's clean-room rule means bug reports and facts,
   or code from a fresh session.
4. The welcome screen at first start: keep it?

## Build (2026-12-18, 02:17)

- Source: rockbox-russ master (upstream 9d8e019c7c + the commits listed by
  `git log upstream/master..master`).
- Configure: `--target=ts17 --ram=4 --rbdir=/.rockbox --type=N`, `EXTRA_DEFINES=-DTS17_RECOVERY_WATCHDOG`
  (as upstream's release), Arm GNU 15.2 on Windows/MSYS2. Build folder
  `rea\build\russ-ts17`.
- Image: `rea\build\russ-ts17\rockbox-ts17-russ-k9.bin`, 843112 bytes, sha256
  2da274af942de546a679526e281a7c67ce151d193119950458b9fa613b4cca1e; for NOR
  0x15000 behind the stub. The ELF's stub sector matched the pinned stub
  (aa13ea64...44f0f) and was dropped (`tools/ts17/mkimage.sh`). Core text
  837280, data 9928, bss 398244.
- Module build ID 0xbcfdfa29 (k8 was 0xf8e36fa6: every module replaced).
- Card folder: `rea\build\russ-ts17-k9-card\.rockbox`, 1257 files: 44 codecs,
  500 plugins, 48 languages, voice files for English and US English
  (Windows speech, 918 + 134 strings, matching this build).
- Not built with GCC 15 (upstream's GCC 10.3 builds them): 23 Arduboy games
  (ardrivin, arduboy1010, ardulem, arduroad, arduwars, armageddon,
  bangbang, beamemup, blockstacker, jezzball, n43, n44, rundhalloween,
  rundino, solitairegb, starhonor, tiny2048, tinyasteroids, tinydepth,
  tinyinvader, tinynstower, trialsofastarok, zuthsrah) and Pokitto's pzero;
  they are absent. Pokitto's roadtrip data needs a network fetch (absent).
- Not on the card: upstream's release assets (TS17 themes, RockGPT models).
- Not tried on the player yet. The migration script was dry-run on a fake
  card (1257 copied and verified, settings carried over).

## Results

Flash and card move, 2026-12-18 10:32 (flashmigrate.sh):

- Flash: 206 of 206 sectors written and read back at NOR 0x15000, sha256
  matches the build. Cell 4222 mV.
- Boot to USB: k9 was on the card's USB screen 4 s after the reset (E:
  mounted 10:32:50), so the ported USB driver enumerates on hardware.
- Card: 1257 files (78 MB) written over the new USB driver and verified
  by hash, 0 differ, in 44 s. config.cfg, .resume.cfg and
  .playlist_control carried over. Old folder:
  E:\.rockbox-before-20261218-103253.

Owner's tests (2026-12-18), and what k10 does about each:

- Worked: menus in US English with no voice; setting the clock, which
  stayed right through 2 minutes powered off; MP3, Ogg and M4A with skip
  and seek; menu and playback keys; keyboard; power on/off; pause on
  headphone unplug; USB drive; reading from the player at 8-10 MB/s;
  charge-only mode; FM radio; recording; setting and clearing a backdrop;
  View OS stacks; games.
- Welcome screen at start: not wanted, ever. k10: no boot hook, plugin
  not built.
- The clock starts at 2000-01-01 when unset. k10: 2027-01-01.
- Noise in the headphones at boot while the logo shows (not in k8). k10:
  the k8 port's anti-pop power-up sequence (audiohw-lark.c,
  LARK_DAC_ANTIPOP).
- Tapping on/off on Now Playing opened the quickscreen. Wanted: the screen
  off. k10: ACTION_WPS_SCREEN_OFF; on/off on a dark screen only lights
  it.
- With the screen off in the menus while music plays, previous, play and
  next only lit the screen. Wanted: they control playback. k10:
  HAVE_DARK_MEDIA_KEYS.
- The database needed a reboot after Initialize Now and counted
  /.rockbox. k10: TAGCACHE_LOWMEM (k8 had it).
- Keyclicks a little louder than k8, and they clicked on Now Playing.
  k10: about 2 dB quieter, and none on Now Playing or the radio screen.
- Writing to the player ran at 3.3-3.5 MB/s, against 5-5.5 on k8.
  Deferred by the owner (DMA writes later).
- Eject in Windows left the USB screen up. k10: an eject leaves for
  charge-only (USB_LEAVE_ON_EJECT).
- Holding play/pause on the USB screen: Windows plays the disconnect
  sound, then connect, then removal at unplug. Expected: the player
  re-enumerates as a charge-only device, so it gets 500 mA.
- FM: the screen went out during a scan; saving presets showed a generic
  failure. k10: the screen stays lit while scanning; the failure message
  gives the file and the error code (cause not found yet).
- Battery dropped a notch quickly. Upstream's table was measured on a
  TS17 (27 h run), while k8's was a guess, so it stays.
- The CPU showed 96 MHz. That is the normal speed: it boosts to 128 MHz
  only when busy (startup, heavy codecs, scans).
- Bluetooth: to test later.
- Answers: keep our keys (with the changes above); no upstream themes; no
  welcome screen.
