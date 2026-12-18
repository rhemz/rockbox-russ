# Suggested contributions to upstream (jaydens-tasty-slop/rockbox)

Ranked by value to upstream's users. Nothing has been sent; each needs the
owner's go.

## How upstream takes contributions (its AGENTS.md)

- **Clean room.** Driver code is written only from documented facts by an
  implementer session that has never seen stock firmware; an analyst
  session writes the facts, and a separate "fact gate" reviews them. The
  session that built this fork read stock firmware, so by upstream's rule
  none of its code can go upstream as-is, generic fixes included. What can
  go: bug reports and facts (registers, values, measurements) for the
  analyst and fact-gate roles, and for generic fixes a description from
  which a fresh session that never read stock firmware writes the code.
- Changes to shared Rockbox code sit behind a target or feature define, so
  other targets build byte-identical.
- Small, focused commits, prefixed with the area; say how it was tested.
- Code of unknown provenance from other forks is not merged.

## Hardware facts (for upstream's analyst and fact gate)

1. **USB speed: packet buffers, auto mode and IN DMA.** Upstream's driver
   moves every packet by the CPU with one buffer per endpoint (our measure
   of that design: ~3.6 MB/s reads). Facts that took reads to ~10.7 MiB/s
   and writes to ~5.4 MiB/s on a TS17: endpoint control bits 1:0 = buffers
   - 1, the IN status free-buffer count, the FIFO auto mode at +0x1a8, the
   EP1 IN auto-transfer block at +0x430 with a DMA channel on request line
   4, 16 KiB storage pieces so card and USB overlap, and the warning that
   OUT by DMA corrupted about 1 in 100 transfers alongside the card's DMA.
   Source: rockbox-ts17 docs/hardware.md "USB". Biggest user-visible win.
2. **Headphone detect works on GPIO63.** Upstream's ts17.h says GPIO63
   stays high with the jack empty or full. With the pad's bits 11:8 cleared
   it reads 0 with headphones in and 1 without (measured 2026-12-15; pause
   on unplug tested by the owner across builds). Likely the pad's pull
   masks the jack switch.
3. **Back at power-on does not reach download mode on this unit.** The
   stub checks the ladder ~2 s after power-on, and the ladder reads low
   (about the level of next) for the first ~1 s of a run, so Back is not
   seen; on/off works. The players page says "with Rockbox, Back works too".
   Worth checking on upstream's units before the stub ships to more people.

## Generic fixes (describe the bug; a fresh session writes the code)

4. **`%n` in vuprintf for targets under 8 MiB.** debug_menu's thread list
   uses `%n`; the default format set leaves it out, so View OS stacks prints
   "R%n" and shifted numbers on the YP3 and the TS17. Fix: FMT_RADIX_n in
   the default set, or the thread list without `%n`.
5. **FAT: a long name cut to 8 characters gets no `~n` tail.**
   create_dos_name() marks a name lossy only for dropped or replaced
   characters, so "13-Fixed-Bold.fnt" became 13-FIXED.FNT, the real 8.3
   name of "13-Fixed.fnt"; Windows then opened the wrong file. Also an
   upstream Rockbox bug.
6. **genlang reuses a stale English id cache.** english.list is trusted
   when newer than english.lang whatever the -t features, so after a
   feature change in a reused build folder every .lng is numbered for the
   old feature set and menus show other strings. CI builds from scratch and
   isn't hit; local builds are.
7. **FAT dates while the clock is unset.** With an RTC that reads invalid
   before it is set, fat_time() writes day 0 / pre-1980 dates that chkdsk
   flags; the build date is the usual fallback.

## Features (upstream may or may not want them)

8. **USB-screen holds:** on/off held 3 s = reboot to download mode,
   play/pause held 3 s = charge only until unplug (a generic
   `usb_power_only_now()` in usb.c plus the target's keys). Today the
   Debug menu's entry needs charge-only mode, so with a computer attached
   download mode needs the power-off procedure.
9. **First Buttonpress Enables Backlight Only: When Not Playing** (generic
   setting, default unchanged).
10. **Set As Backdrop picker** in Theme Settings (generic, no new strings).
11. **Target-settable defaults:** DEFAULT_TALK_MENU, DEFAULT_BACKDROP,
    KEYCLICK_LEVEL_PCT, LARK_VOLUME_DEFAULT.
12. **Building on Windows (MSYS2 with a native Arm GCC):** addtargetdir.pl,
    bmp2rb, genlang, functions.make. Only matters if upstream wants Windows
    contributors.
13. **A power-on press held into Rockbox** no longer counts towards a
    power-off (button-ts17.c).

## Not for upstream

- The keymap (`keymap-ts17.c`) and the defaults: the owner's preferences.
- `tools/ts17/` (Windows dev loop): upstream asks for auto-rockbox.
- Voice files made with the Microsoft voice: its terms are unchecked.
