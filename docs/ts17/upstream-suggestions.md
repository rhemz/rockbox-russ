# Suggested contributions to upstream (jaydens-tasty-slop/rockbox)

Ranked by value to upstream's users. Refreshed 2026-12-18 after the owner
tested k9 (upstream's port with our changes) and k10 was built. Nothing
has been sent; each needs the owner's go.

"Tested" below means tested on the owner's TS17; "k10" means built into
k10 and still to be tested there.

How each section would go upstream:
- **Bug reports** and **hardware facts**: as an issue.
- **Generic fixes** and **features**: as a PR whose code a fresh session
  writes from the description (the clean room, below), or as an issue
  first when upstream might not want it.
- **Not for upstream**: the owner's preferences.

Every change in this fork gets this assessment (CLAUDE.md).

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

   Next: the maintainer's review. Its Testing paragraph says the
   hardware build was the fork's (older upstream base, other local
   changes), so the `english.lang` change is checked by the build only.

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
   it inside upstream's driver (`LARK_DAC_ANTIPOP`).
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
   likely masks the jack switch.
5. **Back at power-on doesn't reach download mode on this unit.** The stub
   checks the ladder about 2 s after power-on. For the first ~1 s of a run
   the ladder reads low (about the level of next), so Back isn't seen;
   on/off works. The players page says "with Rockbox, Back works too".
   Worth checking on upstream's units before the stub ships to more people.

## Generic fixes (describe the bug; a fresh session writes the code)

6. **`%n` in vuprintf for targets under 8 MiB.** debug_menu's thread list
   uses `%n`, which the default format set leaves out. So View OS stacks
   prints "R%n" and shifted numbers on the YP3 and the TS17. Fix: add
   FMT_RADIX_n to the default set, or drop `%n` from the thread list.
   Tested on k8 and k9.
7. **FAT: a long name cut to 8 characters gets no `~n` tail.**
   create_dos_name() marks a name lossy only when characters are dropped or
   replaced. So "13-Fixed-Bold.fnt" became 13-FIXED.FNT, the real 8.3 name
   of "13-Fixed.fnt", and Windows then opened the wrong file. Also an
   official Rockbox bug. Tested on k8.
8. **genlang reuses a stale English id cache.** english.list is trusted
   whenever it is newer than english.lang, whatever the -t features. After
   a feature change in a reused build folder, every .lng is numbered for
   the old feature set and menus show the wrong strings. CI builds from
   scratch and doesn't hit it; local builds do. Tested on k7-k9.
9. **FAT dates while the clock is unset.** If the RTC reads invalid before
   it's set, fat_time() writes day-0 or pre-1980 dates that chkdsk flags.
   The build date is the usual fallback. Tested on k3-k8.
10. **FM: the screen goes out during Auto-Scan Presets** (found on k9). The
    scan runs for many seconds with no key pressed, so the backlight times
    out over its progress. The fix keeps it lit while the scan runs. Status:
    k10.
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

## Features (upstream may or may not want them)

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
