# Suggested contributions to upstream (jaydens-tasty-slop/rockbox)

Ranked by value to upstream's users. Refreshed 2026-12-18 after the owner
tested k9 (upstream's port with our changes) and k10 was built. Each
item needs the owner's go. On 2026-12-18, items 1, 4, 6, 7, 8 and 10 went
as PRs, and item 2's branch is pushed. That evening upstream changed its
rules (`upstream-prs.md`, top):
- only player-specific changes; generic Rockbox core changes belong at
  rockbox.org, where this fork sends nothing;
- every PR description is written by the owner, not by an LLM.

So item 1 was declined, item 10 was closed as generic, and the owner
closed items 6, 7 and 8 (generic too). On 2026-12-19 the owner tested
items 2 and 4 together on the TS17 (the u1 image: upstream master
10c0a1e1eb plus both branches), wrote both descriptions, and both went
ready for review: #45 and #40.

"Tested" below means tested on the owner's TS17; "k10" means built into
k10 and still to be tested there.

**Not everything here goes upstream** (owner, 2026-12-19). Most of this
fork's work is the owner's own features and preferences, and it stays in
the fork. Only a **genuine hardware finding on a player upstream
supports** is a candidate: a pin, register, timing or driver bug on the
TS17, the kind upstream's scope takes. After an issue is worked through,
Claude checks whether it is one. If so, Claude adds it as a candidate
under "Hardware facts" or "Bug reports" below and says so; the owner
decides whether it goes, and writes the PR description or issue.
Anything else is not listed (CLAUDE.md).

How a candidate goes upstream:
- **Hardware facts** from stock firmware: as an issue for upstream's
  analyst and fact gate, or, when the owner chooses, as a PR through our
  own fact gate (`upstream-prs.md`, "Facts from the stock firmware").
- **A bug on the player** found in Rockbox's code: as an issue, or as a
  PR whose code a fresh session writes from the facts (the clean room,
  below).

The "Generic fixes" and "Features" sections below predate this rule and
are kept as a record. Their items stay in the fork unless the owner picks
one.

## How upstream takes contributions (its AGENTS.md)

- **Clean room.** Driver code is written only from documented facts by an
  implementer session that has never seen stock firmware; an analyst
  session writes the facts, and a separate "fact gate" reviews them. The
  sessions that built this fork read stock firmware, so by upstream's rule
  none of their code can go upstream as-is, generic fixes included. What
  can go: bug reports and facts (registers, values, measurements) for the
  analyst and fact-gate roles, and for generic fixes a description from
  which a fresh session that never read stock firmware writes the code.
- Changes to shared Rockbox code sit behind a target or feature define, so
  other targets build byte-identical.
- Small, focused commits, prefixed with the area; say how it was tested.
- Code of unknown provenance from other forks is not merged.

## Bug reports (config and code upstream already has)

1. **The Tengsen config lacks yp3.h's low-memory switches** (found on k9).
   `config/tengsen.h` and `ts17.h` define `HAVE_TAGCACHE` but not
   `TAGCACHE_LOWMEM`. At 4 MiB there is no dircache or RAM database, so
   the commit has no buffer: Settings > General Settings > Database >
   Initialize Now ends in "please reboot", and the commit happens at the
   next boot. `check_dir()` also walks folders that have a
   `database.ignore` (all of `/.rockbox`) looking for an unignore, so the
   scan is slow and its count is inflated. yp3.h's other switches, each
   with its reason given there, are missing for the same players:
   - `HAVE_FS_SCAN_YIELD`: keys get lost during long folder scans.
   - `HAVE_NO_FREE_RECOUNT`: the forced free-space recount freezes the UI
     for about 35 s on a 32 GB card.
   - `PLAYBACK_SEEK_UNLOADED_ENDS_FFRW`: a hold-seek then a skip can leave
     playback paused for good.
   - `HAVE_YESNO_WORDWRAP`: on the narrow screen, yes/no prompts scroll
     instead of wrapping.

   The fix is config only. Status: k8 ran with all of them; on k9 the
   owner hit the database symptoms; k10 has them in `ts17.h`, and on k10
   Initialize Now works without a reboot (owner, 2026-12-18).
   **Sent 2026-12-18 as PR jaydens-tasty-slop/rockbox#35, ready for
   review** (draft until that test passed), the first upstream PR and the
   model for the rest (`upstream-prs.md`):
   - Two commits, in `ts17.h` only. The TS28 is left alone because it
     isn't tested.
   - Upstream's newer master shows a "Database full" splash under
     `TAGCACHE_LOWMEM` whose string exists only for `yp3`. So the PR also
     makes that `english.lang` selector `yp3,ts17`. This fork needs the
     same when it next syncs upstream.
   - Trade-off stated in the PR: the low-memory database drops Database
     Export/Import, the Auto-Resume menu and PictureFlow's database
     integration (as on the YP3).

   **Closed by the maintainer, 2026-12-18:**
   - He doesn't want `TAGCACHE_LOWMEM` on the TS17. 4 MB is enough for a
     full database; the mode is for 512 KB players and brings limitations.
   - The reboot-to-enable behaviour is upstream Rockbox's, and Rockbox is
     reworking that logic.
   - He asked for PR descriptions written by people.

   The fork kept `TAGCACHE_LOWMEM` through k11. From k12 (2026-12-21)
   it doesn't either: the owner prefers the full database's features to
   building it without a reboot. Nothing left to send here.

## Hardware facts (for upstream's analyst and fact gate)

2. **Boot noise in the headphones.** Upstream's `lark_dac_power_up()`
   switches the output stage straight to its connected state. Its own
   comment says this thumps and settles over seconds, and the owner heard
   noise through the boot logo on k9. Our earlier port powered up quietly
   (k1-k8) with this order:
   - fast-charge the reference (bit 1 for 10 ms, only when it was off);
   - switch on the analog stages one by one;
   - run two slow full-scale ramps through FIFO0 at 48 kHz;
   - then set the connected values, which are the same as upstream's.

   The analyst would take the values and order from our port's
   `pcm-ts17.c` notes (rockbox-ts17). Status: tested on k1-k8; k10 runs
   it inside upstream's driver (`LARK_DAC_ANTIPOP`). **Written through our
   fact gate.** Branch `lark-dac-quiet-power-up` (`LARK_DAC_QUIET_POWER_UP`,
   set in `ts17.h`). **Sent 2026-12-19 as PR
   jaydens-tasty-slop/rockbox#45, ready for review**, with the owner's own
   description.
   - Facts: `up-facts/lark-dac-antipop.approved.md` (outside the repo).
   - The gate passed the register sequence as facts.
   - The quiet builds k1-k8 left the reference's bits 11:10 as found
     rather than `REF_RUN`'s value. So k10, and this branch, are the first
     tests with upstream's reference value.
   - Hardware test, 2026-12-19: the u1 image (upstream master 10c0a1e1eb
     plus this branch and item 4's) was quiet at power-on with headphones
     in, through the boot logo, on the owner's headphones and IEMs. Both
     branches were rebased onto that master first, so each matches what
     ran.
   - Both this branch and item 4's add to the same spot in `ts17.h`, so
     whichever merges second needs a small rebase.
3. **USB speed: packet buffers, auto mode and IN DMA.** Upstream's driver
   moves every packet with the CPU, one buffer per endpoint; we measured
   that design at about 3.6 MB/s reads. The facts below took a TS17 to
   about 10.7 MiB/s reads and 5.4 MiB/s writes (k8):
   - endpoint control bits 1:0 = number of buffers - 1;
   - the IN status free-buffer count;
   - the FIFO auto mode at +0x1a8;
   - the EP1 IN auto-transfer block at +0x430, with a DMA channel on
     request line 4;
   - 16 KiB storage pieces, so the card and USB overlap;
   - a warning: OUT by DMA corrupted about 1 in 100 transfers alongside
     the card's DMA.

   Source: rockbox-ts17 `docs/hardware.md` "USB". Status: tested on k9 on
   top of upstream's code, with reads at 8-10 MB/s. Writes there were
   3.3-3.5 MB/s against k8's 5-5.5, which points at the card write path,
   not USB (not yet investigated). Biggest user-visible gain.

   Still to measure before any of this goes as a fact (k11, 2026-12-18):
   the RAM test image tries OUT DMA where a fault costs nothing, and
   shows whether the DMA sees PSRAM's cache when given the cached view.
   Upstream's drivers give it the uncached view (L-F-0023); our USB
   driver gives it the cached one. Whatever comes out goes with this item
   as facts.
4. **Headphone detect works on GPIO63.** Upstream's `ts17.h` says GPIO63
   stays high whether the jack is empty or full. With the pad's bits 11:8
   cleared, it reads 0 with headphones in and 1 without. Measured
   2026-12-15; pause on unplug tested by the owner on k3-k9. The pad's pull
   likely masks the jack switch. **Sent 2026-12-18 through our fact gate
   as draft PR jaydens-tasty-slop/rockbox#40; ready for review
   2026-12-19** with the owner's own description, after the u1 hardware
   test (item 2): pause on unplug and resume on plug-in both worked.
   - Facts: `up-facts/ts17-headphone-detect.approved.md`.
   - It follows upstream's own TS28 code, which already reads a plug on
     GPIO63.
5. **Back at power-on doesn't reach download mode on this unit.** The stub
   checks the ladder about 2 s after power-on. For the first ~1 s of a run
   the ladder reads low (about the level of next), so Back isn't seen;
   on/off works. The players page says "with Rockbox, Back works too".
   Worth checking on upstream's units before the stub ships to more people.
   Still the same on k12 (2026-12-21), with upstream's ladder pad fix
   (`21eef3aca9`) in: Rockbox starts instead. The owner doesn't need it
   on this unit.

## Generic fixes (a record; out of upstream's scope since 2026-12-18)

6. **`%n` in vuprintf for targets under 8 MiB.** debug_menu's thread list
   uses `%n`, which the default format set leaves out. So View OS stacks
   prints "R%n" and shifted numbers on the YP3 and the TS17. Tested on k8
   and k9. **Sent 2026-12-18 as draft PR jaydens-tasty-slop/rockbox#37**:
   - a feature define, `HAVE_PRINTF_N`, set in `ts17.h`, adds `%n` to the
     default set;
   - it changes vuprintf rather than the thread list, because the
     `cue_playlist` plugin also uses `%n`.

   **Closed by the owner, 2026-12-18** (generic core).
7. **FAT: a long name cut to 8 characters gets no `~n` tail.**
   create_dos_name() counts a name as lossy (a `~n` tail from the start)
   when characters are dropped or replaced, or the extension is cut, but
   not when the base name is cut to 8. Every new short name is already
   checked against the folder's other short names. So the clash depends
   on the order the files are made:
   - "13-Fixed-Bold.fnt", made first, takes the plain 13-FIXED.FNT;
   - "13-Fixed.fnt", made after it, gets a tail, but Windows matches its
     long name against the Bold file's short name, and opens the wrong
     file.

   Also an official Rockbox bug. Tested on k8. **Sent 2026-12-18 as draft
   PR jaydens-tasty-slop/rockbox#39** (feature define, set in
   `ts17.h`). The fork's own version of this fix (`fat.c`) does the same.
   **Closed by the owner, 2026-12-18** (generic core).
8. **genlang reuses a stale English id cache.** english.list is trusted
   whenever it is newer than english.lang, whatever the -t features. After
   a feature change in a reused build folder, every .lng is numbered for
   the old feature set and menus show the wrong strings. Tested on k7-k9.
   Upstream already avoids the common case on its own players with an
   `rm english.list` in `apps/apps.make` (since 2026-11-22). **Sent
   2026-12-18 as draft PR jaydens-tasty-slop/rockbox#38**:
   - it fixes this in genlang for every target and drops that `rm`;
   - it closes a race between the parallel genlang runs of one build. The
     old genlang gave a wrong `.lng` in 1 of 180 runs under load.

   This is a host tool, fully tested on the PC, so there's no player test
   to wait for. **Closed by the owner, 2026-12-18** (generic core).
9. Moved to "Not for upstream" (FAT dates while the clock is unset).
10. **FM: the screen goes out during Auto-Scan Presets** (found on k9). The
    scan runs for many seconds with no key pressed, so the backlight times
    out over its progress. The fix keeps it lit while the scan runs. Status:
    k10. **Sent 2026-12-18 as draft PR jaydens-tasty-slop/rockbox#36**:
    - `HAVE_FM_SCAN_BACKLIGHT`, set in `ts17.h`;
    - every half second, as the shortest timeout is one second.

    **Closed by the maintainer, 2026-12-18:** a generic Rockbox core
    feature, for rockbox.org. The fork keeps its own version.
11. **`rocks.sh` lists with CRs.** On a CRLF checkout, CATEGORIES,
    CARDFILES and viewers.config entries carry a CR, which makes folders
    and files on the card with CR in their names. Status: fixed in
    `tools/yp3/rocks.sh`, tested by staging k9 and k10.
12. **The USB RAM disk overruns its memory** (`usb_storage.c`, found
    2026-12-18). With `USB_USE_RAMDISK` and the usual dynamic allocation,
    `ramdisk_buffer` points just past the transfer buffers, but the
    allocation is sized without the disk: the RAM disk lands on whatever
    follows. The fix adds the disk to both allocation sizes. Only builds
    that define `USB_USE_RAMDISK` see it (none of upstream's targets do).
    How: an issue, low priority. Status: fixed here for the k11 RAM test
    image.

## Features (a record; the fork's own, not candidates unless the owner picks one)

13. **USB-screen holds.** Holding on/off 3 s reboots to download mode;
    holding play/pause 3 s switches to charge only until unplug, through a
    generic `usb_power_only_now()` in usb.c plus the target's keys. Today
    the Debug menu's entry needs charge-only mode, so with a computer
    attached download mode needs the power-off procedure. Tested on k5-k9.
14. **Eject leaves the USB screen** (k10, `USB_LEAVE_ON_EJECT`). When the
    host ejects every LUN with an explicit LoEj (Windows' Eject), the
    player leaves for charge only, once the CSW is out, by the same path
    as the play/pause hold. Official Rockbox took out "leave on eject" in
    2009 because Windows unlocks idle drives. Keying it on LoEj only avoids
    that, so it could be offered behind a define. Status: k10.
15. **Media keys on a dark screen** (k10, `HAVE_DARK_MEDIA_KEYS`). On a
    dark screen with a track loaded, a target's chosen keys act as
    previous, play/pause and next anywhere except Now Playing. A generic
    hook in button.c (`button_set_dark_press_map()`) maps the press to
    Rockbox's multimedia buttons; the target names its keys. Useful on
    players whose ring keys mean back and enter in lists. Status: k10.
16. **First Buttonpress Enables Backlight Only: When Not Playing.** A
    generic setting; the default is unchanged. Tested on k6-k9.
17. **A Now Playing key that turns the screen off** (k10,
    `HAVE_SCREEN_OFF_KEY`, `ACTION_WPS_SCREEN_OFF`); the key on a dark
    screen only lights it.
18. **Keyclicks only in menus and lists** (k10, `KEYCLICK_NOT_ON_PLAYERS`).
19. **Set As Backdrop picker** in Theme Settings. Generic, with no new
    strings. Tested on k8 and k9.
20. **Target-settable defaults:** DEFAULT_TALK_MENU, DEFAULT_BACKDROP,
    KEYCLICK_LEVEL_PCT, LARK_VOLUME_DEFAULT, and now LARK_RTC_START_YEAR (an
    unset clock starts at a recent date).
21. **Building on Windows (MSYS2 with a native Arm GCC):** addtargetdir.pl,
    bmp2rb, genlang, functions.make. Only matters if upstream wants Windows
    contributors.
22. **A power-on press held into Rockbox** no longer counts towards a
    power-off (button-ts17.c). Tested on k9.
23. **Natural voice files** (Kokoro through sherpa-onnx, local, Apache-2.0;
    `tools/ts17/voice/`). Upstream ships no voice files for the TS17.
    Ours are Windows scripts; an engine for Rockbox's own `tools/voice.pl`
    would let a Linux CI make them. Best raised as an issue first. Status:
    k10 voice files made with it.

## Not for upstream

- FAT dates while the clock is unset (was item 9; skipped by the owner,
  2026-12-18). If the clock reads invalid, `fat_time()` writes day-0 or
  pre-1980 dates. That happened only with our earlier port's clock driver
  (k3-k8). Neither upstream player reads invalid:
  - upstream's TS17 clock reads 2000-01-01 after a stop (seen on k9);
  - the YP3's builds its date from a year-2000 calendar.

  The fork keeps its fix (`fat.c`) as harmless.
- The keymap (`keymap-ts17.c`) and the defaults: the owner's preferences.
- No welcome screen on the owner's TS17 (`apps/plugins/SOURCES`): a
  preference.
- `tools/ts17/` (Windows dev loop): upstream asks for auto-rockbox.
- Voice files made with the Microsoft voice: its terms are unchecked. The
  Kokoro voice choice (Nicole, Isabella) is a preference.
- The FM preset error message with the file name and errno: a diagnostic
  until the cause is found.
- The USB transfer stats screen and the USB RAM test image (k11): tools
  for this fork's USB driver (upstream's moves every packet by the CPU).
  Their findings go upstream as facts (item 3).
- CI only on pull requests labeled `run-ci`: the fork's Actions budget.
  The fork's `release` workflow also fetches the theme and model assets
  from upstream's release rather than `github.repository`'s, which only a
  fork needs (upstream's own CI finds them).
