# TS17: what comes from upstream and what from our port

This fork (rockbox-russ) starts from jaydens-tasty-slop/rockbox, whose TS17
port was released 2026-12-16. Our independent port (k1-k8, backup in the
private repo rockbox-ts17) was compared with it area by area on 2026-12-18.
Rule: keep upstream's code where it is as good or better (less divergence,
easier merges); bring ours where upstream lacks the feature, ours is better,
or the owner chose ours.

| Area | Upstream | Ours (k8) | In this fork | Why |
|---|---|---|---|---|
| Image and rescue stub | stub v2 at NOR 0x14000, image from 0x15000 | same layout, same stub | upstream | byte-identical stub (sha256 aa13ea64...44f0f, the one on the player) |
| SD card | DMA, high speed at 38.4 MHz | DMA, high speed at 32 MHz | upstream | faster clock, same approach |
| USB driver | every packet by the CPU, one buffer per endpoint | packet buffers, EP1 IN by DMA, 16 KiB storage pieces: reads ~10.7 MiB/s, writes ~5.4 | ours in normal builds (`usb-drv-lark-dma.c`), upstream's in dev builds | about 3x faster reads, proven on the player; dev builds need upstream's extra endpoints for the serial console |
| Clock | RTC_0 + 8 Hz counter with its rate calibrated, alarm, `rtc.dat` | RTC_0 + 8 Hz counter, `ts17-clock.bin` | upstream | rate calibration and wake-up alarm |
| Backlight | PWM levels 1-10, default 6 | the same | upstream | equal |
| Power off, crashes | waits for on/off release, battery calibration, failsafe power-off | similar | upstream | equal or better |
| Keys (driver) | ladder with two-tick debounce | ladder, headphone jack, USB-screen holds, power-on press guard | upstream's driver + our three additions | ours adds features upstream lacks |
| Headphone detect | none ("GPIO63 stays high") | GPIO63 with the pad's pull cleared; unplug pauses (owner-tested) | ours | works on this player |
| Keymap | shared YP3 keymap, on/off tap = home | `keymap-ts17.c`: the owner's tested layout, quickscreen | ours, with radio and recording screens added | the owner's choice (k2-k8) |
| Plugin keymaps | TS17 keys in 61 plugins | 30 plugins | upstream's, plus ours for chip8 and midi (midi built again) | upstream covers 27 of our 30; doom stays out (owner) |
| First keypress in the dark | Rockbox's yes/no | adds When Not Playing (TS17 default) | ours | owner's request (k6) |
| USB screen | Debug > Reboot to USB download mode (needs charge-only) | on/off 3 s = download mode, play/pause 3 s = charge only | both | the holds work while a computer has the card |
| Backdrop | Rockbox's (browse with Show Files: All) | Theme Settings > Set As Backdrop picker, default none | ours | owner's request (k8) |
| Defaults | volume -25 dB, voice menus on, cabbiev2 backdrop | -40 dB, voice menus off, black, keyclick 120/140/175 % | ours | owner's choices |
| Text, fonts | UTF-8 with a Windows-1252 fallback | the same | upstream | equal |
| FAT short names | Rockbox's (a name cut to 8 characters gets no `~n`) | `~n` for cut names | ours | fixes Windows opening the wrong file |
| FAT dates, clock unset | invalid dates | build date | ours | chkdsk-clean |
| Debug > View OS stacks | `%n` unsupported under 8 MiB: garbled | `%n` always on | ours | fixes the screen |
| Language files | genlang reuses a stale id cache after a feature change | cache keyed on target and features | ours | fixes mislabelled menus |
| Building on Windows | Linux CI only | MSYS2 + native Arm GCC fixes | ours | the owner builds on Windows |
| Voice files | none shipped | Windows speech (Zira), English and US English | ours | voice works; made for this fork's string set |
| Bluetooth, FM radio + RDS, recording, 128 MHz, battery offset, welcome screen, more plugins | yes | no | upstream | new for the owner |
| Dev tools on Windows | auto-rockbox (Linux) | lark, flash/sync, card migration, voice scripts | ours in `tools/ts17/` | Windows host |

After the owner's k9 tests (2026-12-18), k10 changes these:

| Area | Upstream | Ours (k8) | In this fork from k10 | Why |
|---|---|---|---|---|
| DAC power-up | straight to connected (its comment: thumps, settles over seconds) | stock's anti-pop order: reference fast-charge, stages in order, two ramps | ours inside upstream's driver (`LARK_DAC_ANTIPOP`) | k9 made noise at boot; k8 didn't |
| Low-memory switches | in yp3.h only, not tengsen.h | from yp3.h | ours: HAVE_FS_SCAN_YIELD, HAVE_NO_FREE_RECOUNT, PLAYBACK_SEEK_UNLOADED_ENDS_FFRW, HAVE_YESNO_WORDWRAP in ts17.h; TAGCACHE_LOWMEM too in k10-k11, dropped in k12 (the owner prefers the full database and its reboot, 2026-12-21) | k9's database needed a reboot and scanned /.rockbox |
| Battery table | measured on a TS17 (27 h run) | the YP3's, a guess | upstream | measured beats guessed |
| CPU | 96 MHz, boosted to 128 MHz when busy | 96 MHz fixed | upstream | more headroom |
| Welcome screen | first boot, once per release | none | none (no boot hook, plugin not built) | the owner's choice |
| Now Playing on/off | (upstream's keymap: home) | quickscreen | screen off; dark on/off only lights | the owner's choice |
| Dark screen, music on | keys act as in the screen shown | same | previous/play/next control playback outside Now Playing | the owner's choice |
| Keyclick | Rockbox's | 120/140/175 % | 95/110/140 %, none on Now Playing or the radio | the owner's choice |
| USB eject | stays on the USB screen (as official Rockbox) | same | leaves for charge only | the owner's choice |
| Unset clock | 2000-01-01 | 2000-01-01 | 2027-01-01 | the owner's choice |

Commits that carry our side are listed by `git log upstream/master..master`.
