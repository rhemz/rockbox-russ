# rockbox-russ: Rockbox for the TS17, the way I like it

This is a fork of [jaydens-tasty-slop/rockbox](https://github.com/jaydens-tasty-slop/rockbox)
for the TS17 player (Actions "Lark" SoC: Cortex-M4F, 4 MiB PSRAM, 4 MiB
NOR, 128x160 LCD, microSD, Bluetooth, FM). It combines two ports:

- upstream's TS17 port, released 2026-12-16;
- the features and preferences of my own independent TS17 port (builds
  k1-k8, kept in a private backup repo).

Where both had something, the better one stays; the reasons are in
[docs/ts17/integration.md](docs/ts17/integration.md).

General Rockbox information is in [docs/README](docs/README) and at
[rockbox.org](https://www.rockbox.org). The rest of this page covers what
is specific to this fork.

**Current build: k15** (flashed 2027-01-01, all its checks passed): k14 plus upstream up to 2026-12-28
(jaydens-tasty-slop/rockbox `8e6f7061fd`): playback and buffering faults
fixed, fragmented MP4 files and long audiobooks, large covers in Opus and
Ogg, and Bluetooth pairing only from the menu. Test plan:
[docs/ts17/test-plan-k15.md](docs/ts17/test-plan-k15.md).

k14 (flashed 2026-12-26): k12 plus **kids mode**,
which locks a player to a short main menu and a few plugins until a
parent enters a PIN (k13, flashed 2026-12-25), and at bedtime closes the
plugins and the Music folder (k14). **[Kids mode, with pictures](docs/ts17/kids-mode-guide.md)**; the exact
rules: [docs/ts17/kids-mode.md](docs/ts17/kids-mode.md); test plan for both:
[docs/ts17/test-plan-k13.md](docs/ts17/test-plan-k13.md). k12 (flashed
2026-12-21) is k11 plus upstream up to 2026-12-18
(jaydens-tasty-slop/rockbox `10c0a1e1eb`: the key ladder's pad set at
every start, Random Folder Advance on big cards), and the full database
again instead of the low-memory one (the owner's choice); its test plan,
with every k10 check still open:
[docs/ts17/test-plan-k12.md](docs/ts17/test-plan-k12.md). Earlier:
[k11](docs/ts17/test-plan-k11.md) (USB write timing; the USB RAM test
image for OUT DMA was a test only),
[k10](docs/ts17/test-plan-k10.md). Where USB time goes, and the plan for
faster writes: [docs/ts17/usb-performance.md](docs/ts17/usb-performance.md).

## Feature status

Legend:
- ✅ tested OK on the owner's TS17 (build noted)
- 🧪 in k10-k14, awaiting test
- ⚠️ known problem
- ⏸ deferred
- ➖ not in this fork

| Feature | Status | Notes |
|---|---|---|
| Playback: MP3, Ogg, M4A/AAC, FLAC | ✅ k8-k9 | skip and seek; all 44 codecs built |
| Changes of song, covers, mixed formats in a folder | ✅ k15 | upstream's fixes: the buffer overwritten by a song at its very end, garbled song details, a song skipped or playback standing still behind a kept cover |
| Fragmented MP4 (DASH, HLS downloads) | ✅ k15 | upstream's; AAC and ALAC |
| Long M4A/M4B audiobooks | ✅ k15 | upstream's: open without reading all their tables, seek to the exact place |
| Opus, Ogg and Speex with a large cover | ✅ k15 | upstream's: start at once |
| Menus in US English | ✅ k9 | |
| Voice menus | 🧪 k10 | Kokoro neural voices: Nicole (US English), Isabella (UK English); off by default |
| Keymap (own `keymap-ts17.c`) | ✅ k9 | with radio, recording and keyboard screens |
| on/off on Now Playing = screen off | 🧪 k10 | on a dark screen on/off only lights it |
| Media keys on a dark screen | 🧪 k10 | previous, play/pause and next control playback anywhere but Now Playing |
| First key in the dark only lights the screen, unless music plays | ✅ k6-k9 | setting "When Not Playing" |
| Keyclick in menus only, quieter | 🧪 k10 | none on Now Playing or the radio |
| Headphone unplug pauses | ✅ k3-k9 | GPIO63; upstream version tested 2026-12-19 and sent: jaydens-tasty-slop/rockbox#40 |
| Power on/off, power-on press guard | ✅ k9 | |
| Quiet boot with headphones in | 🧪 k10 | anti-pop power-up; k9 made noise; upstream version quiet on hardware 2026-12-19 and sent: jaydens-tasty-slop/rockbox#45 |
| Clock: set, kept over power-off | ✅ k9 | unset clock now starts 2027-01-01 (🧪 k10) |
| USB mass storage | ✅ k9 | reads 8-10 MB/s from the player |
| USB writes to the player | ⚠️ k11 | 4.3 MB/s (a checked 256 MiB file), against 5-5.5 on k8. k11's timing: the card write is the slow side, plus ~1 ms between 16 KiB pieces; OUT DMA wouldn't help and stays off. Plan: `docs/ts17/usb-performance.md` |
| USB transfer stats (System > Debug, last item) | ✅ k11 | USB receive against card write timing; play/pause clears; kept until power off |
| USB RAM test image (not a build: test only) | ✅ k11 | 1 MiB RAM disk instead of the card, card writes dropped, OUT DMA modes picked by `tools/ts17/usbramtest.cs`; reproduced the OUT DMA fault without the card (2026-12-18) |
| USB screen: play/pause 3 s = charge only, on/off 3 s = download mode | ✅ k5-k9 | |
| Windows Eject leaves the USB screen | 🧪 k10 | for charge only until unplugged |
| Charge-only USB mode | ✅ k9 | |
| Database | 🧪 k12 | the full database, as upstream has it: Export/Import Modifications, Automatic Resume, PictureFlow from an album; after Initialize Now or Update Now it is ready after a reboot. k10-k11 had the low-memory mode (no reboot, fewer features; ✅ k10), dropped by the owner's choice 2026-12-21 |
| Keys after a reset of the ladder's pad | 🧪 k12 | upstream's fix: Rockbox sets the always-on pad the key ladder needs at every start (only stock firmware did) |
| Random Folder Advance on a big card | 🧪 k12 | upstream's fix: reads the folder list as it goes; says when it is too long to edit |
| Kids mode | 🧪 k14 | Settings > Kids Mode. A kid's player: main menu of Files, Now Playing, Recording, FM Radio, Bluetooth, Plugins; no settings, context menus or quickscreen; six allowed plugins (a parent picks them); music files only; volume cap; no plugins and nothing from `/Music` at bedtime (19:00 to 06:30 unless set); charge-only USB; its own settings file. Vol+ and play/pause held 2 s, then a four-key PIN, gives a parent session until power off. [Guide with pictures](docs/ts17/kids-mode-guide.md), [reference](docs/ts17/kids-mode.md) |
| FM radio, RDS | ✅ k9 | upstream's |
| FM auto-scan keeps the screen lit | 🧪 k10 | |
| FM presets save | ⚠️ k9 | the save fails; k10 shows the error code |
| Recording (microphone) | ✅ k9 | upstream's |
| Bluetooth audio | ✅ k15 | upstream's: pairs, plays and reconnects; from k15 only a device you connect to from the menu can pair, and an absent headset is called for 5 minutes at most (these two not tested on hardware) |
| Backdrop picker (Theme Settings > Set As Backdrop) | ✅ k8-k9 | default black, no backdrop |
| Debug > View OS stacks readable | ✅ k8-k9 | `%n` fix |
| Plugins and games | ✅ k9 | 499 plugins; chip8 and midi have TS17 keys |
| Battery level | ✅ k9 | upstream's measured table |
| CPU 96 MHz, 128 MHz when busy | ✅ k9 | upstream's |
| Pitch, timestretch, cuesheets | ⏸ | built in, not tested (owner deferred) |
| 14 Arduboy games | ➖ | C++ that GCC 15 can't build (upstream CI uses GCC 10.3) |
| Doom | ➖ | not wanted |
| First-boot welcome screen | ➖ | removed |
| Upstream's TS17 themes, RockGPT models | ➖ | not fetched (release assets) |

## How this fork differs from upstream

### Behaviour and defaults

| Area | Upstream | This fork |
|---|---|---|
| Keymap | the shared YP3 keymap; on/off tap = Home | `apps/keymaps/keymap-ts17.c`: the ring works as the YP3's five keys; hold previous = main menu; hold next = quickscreen; Vol keys = volume (in the keyboard: cursor) |
| on/off tapped | Home | lists: Now Playing; Now Playing: screen off; elsewhere: back; dark screen: only lights it |
| Dark screen, track loaded | keys act on the screen shown | previous, play/pause and next control playback outside Now Playing |
| First key in the dark | Rockbox's yes/no setting (off) | adds "When Not Playing" (the default here) |
| Keyclick | Rockbox's levels, on every screen | 95/110/140 %, none on Now Playing or the radio |
| USB screen | download mode via Debug, reachable only in charge-only mode | on/off 3 s = download mode; play/pause 3 s = charge only; Windows Eject = charge only |
| Headphones | no detect | unplug pauses |
| FM auto-scan | screen times out | stays lit |
| Unset clock | 2000-01-01 | 2027-01-01 |
| Welcome screen | first boot, once per release | none |
| Defaults | volume -25 dB, voice menus on, cabbiev2 backdrop | -40 dB, voice menus off, no backdrop |
| Theme Settings | browse for a backdrop with Show Files: All | Set As Backdrop picker |
| Voice files | none shipped | made for the build's strings with Kokoro (neural, local) |
| Kids mode | none | a player can be locked for a kid, with a parent PIN ([docs/ts17/kids-mode.md](docs/ts17/kids-mode.md)); off until turned on |

### Configuration (`firmware/export/config/ts17.h`)

- **Added from yp3.h** (each solves a problem on this player; k10-k11
  also had `TAGCACHE_LOWMEM`, dropped in k12 for the full database):
  - `HAVE_FS_SCAN_YIELD`
  - `HAVE_NO_FREE_RECOUNT`
  - `PLAYBACK_SEEK_UNLOADED_ENDS_FFRW`
  - `HAVE_YESNO_WORDWRAP`
- **Fork switches:**
  - `HAVE_HEADPHONE_DETECTION` and `LARK_DAC_ANTIPOP`
  - `HAVE_SCREEN_OFF_KEY` and `HAVE_DARK_MEDIA_KEYS`
  - `KEYCLICK_NOT_ON_PLAYERS` and `KEYCLICK_LEVEL_PCT`
  - `USB_LEAVE_ON_EJECT`
  - `LARK_RTC_START_YEAR`
  - `HAVE_KIDS_MODE`: kids mode (`apps/kids_mode.c`)
  - `TS17_USB_RAMTEST` (a build define, test image only): mass storage serves a RAM disk (`USB_USE_RAMDISK`, `USB_STORAGE_ALLOC_HARD`), card writes are dropped (reported done, never made), and USB OUT DMA runs in the modes the PC picks
  - `DEFAULT_TALK_MENU`, `DEFAULT_BACKDROP`, `DEFAULT_BL_FILTER_FFKP`, `LARK_VOLUME_DEFAULT`
- **Normal builds:**
  - `USB_NUM_ENDPOINTS` 3
  - 16 KiB USB storage buffers
- **Removed:** the first-boot welcome (`AUTOROCK`) and its plugin.

### Performance

| | Upstream | This fork |
|---|---|---|
| USB reads from the player | every packet moved by the CPU, one buffer per endpoint (~3.6 MB/s when this design was measured in the k-port) | packet buffers + EP1 IN by DMA: 8-10 MB/s (k9) |
| USB writes to the player | CPU | CPU (OUT DMA reads the FIFO out of step with the packets in every mode tried, card or not, so it stays off outside the RAM test image): 4.3 MB/s on k11, 3.3-3.5 on k9, 5-5.5 on k8 (⚠️ open: the card write is the slow side) |
| Folder scans, free-space count | can freeze the UI | yield per entry; no forced full-FAT recount (~35 s on a 32 GB card) |

### Drivers and shared code

| File | Change |
|---|---|
| `firmware/target/arm/lark/usb-drv-lark-dma.c` | the k-port's USB driver, used in normal builds (dev builds keep upstream's `usb-drv-lark.c`, whose extra endpoints carry the serial console); times bulk OUT transfers; OUT DMA variants only in the RAM test image |
| `firmware/target/arm/lark/xferstats-lark.c` | USB and card transfer timing for System > Debug > USB transfer stats |
| `firmware/target/arm/lark/usb-ramtest-lark.c` | the USB RAM test (test image only): RAM disk layout, checks on every sector that arrives, STATS.TXT, card-read load |
| `firmware/target/arm/lark/sd-lark.c` | write and read timing; the RAM test image drops card writes |
| `firmware/target/arm/lark/audiohw-lark.c` | optional anti-pop power-up |
| `firmware/target/arm/lark/rtc-lark.c` | settable start year for an unset clock |
| `firmware/target/arm/tengsen/ts17/button-ts17.c` | headphone detect, USB-screen holds, power-on press guard |
| `firmware/drivers/button.c` | When Not Playing filter; hook for media keys on a dark screen; dark on/off only lights the screen |
| `firmware/usbstack/usb_storage.c` | optional leave-on-eject; the RAM disk's memory is now allocated (it overran the buffer before); RAM test hooks |
| `firmware/usb.c` | `usb_power_only_now()`; `usb_charge_lock()`: charge only whatever the mode and the keys say (a locked kid's player) |
| `firmware/common/fat.c` | `~n` for names cut to 8 characters; build date while the clock is unset |
| `firmware/common/vuprintf.c` | `%n` on players under 8 MiB |
| `firmware/font.c` | UI font pin on the Lark |
| `apps/` | keymap, screen-off action, media-key map, keyclick filter, backdrop picker, settable defaults, FM scan backlight and save diagnostics, USB transfer stats screen |
| `apps/kids_mode.c`, and hooks in `action.c`, `plugin.c`, `root_menu.c`, `menu.c`, `onplay.c`, `filetree.c`, `settings.c`, `main.c`, `menus/main_menu.c`, `menus/bluetooth_menu.c` | kids mode: the allowed actions, plugins and screens, the kids' main menu, the PIN, a kid's own settings files; each hook is one `HAVE_KIDS_MODE` block (`tools/ts17/kids/check.sh` checks they are all there, reads the golden files, and runs `logictest.sh`: the PIN, bedtime and plugin list arithmetic on the PC) |
| `tools/genlang` | the English id cache is keyed on the features; on Windows, losing the race to replace it while another genlang reads it is no error |
| build scripts | Windows (MSYS2) fixes; `tools/yp3/rocks.sh` reads CRLF lists |

## Modes and keys

Starting, stopping, USB, charging and recovery with this firmware and the
pinned rescue stub at NOR 0x14000. Ring keys: M (top), previous (left),
next (right), Back (bottom), play/pause (centre); Vol+, Vol- and on/off are
separate.

```mermaid
stateDiagram-v2
    direction TB
    [*] --> Off
    Off --> BootChain: press on/off, or plug in USB
    state "Boot chain (screen dark 2-3 s): boot ROM, then the rescue stub" as BootChain
    BootChain --> StubCheck
    state StubCheck <<choice>>
    StubCheck --> DownloadMode: USB power in and on/off held through the stub's check
    StubCheck --> DownloadMode: no valid Rockbox image
    StubCheck --> Rockbox: otherwise (no welcome screen)

    state "USB download mode (ADFU, screen dark)" as DownloadMode
    DownloadMode --> BootChain: flashed or booted from the PC (tools/ts17)

    state Rockbox {
        [*] --> Lit
        state "Screen lit" as Lit
        state "Screen dark" as Dark
        Lit --> Dark: backlight timeout, or on/off on Now Playing
        Dark --> Lit: on/off (only lights)
        Dark --> Lit: previous / play / next with a track loaded, outside Now Playing (acts as a media key)
        Dark --> Lit: any key, nothing playing (only lights)
        Dark --> Lit: any key while playing (acts)
    }

    Rockbox --> USBPlug: plug into a computer
    state USBPlug <<choice>>
    USBPlug --> MassStorage: USB Mode = Mass Storage (a held key swaps)
    USBPlug --> ChargeOnly: USB Mode = Charge Only (a held key swaps)
    USBPlug --> ChargeOnly: a locked kid's player, always (kids mode)

    state "USB screen: the card is a drive on the PC" as MassStorage
    MassStorage --> Rockbox: unplug
    MassStorage --> ChargeOnly: play/pause held 3 s, or Eject in Windows
    MassStorage --> DownloadMode: on/off held 3 s

    state "Charge only: menus run, battery charges" as ChargeOnly
    ChargeOnly --> Rockbox: unplug
    ChargeOnly --> DownloadMode: System > Debug > Reboot to USB download mode

    Rockbox --> Off: on/off held 2 s (settings and resume saved)
    Rockbox --> Off: crash or hang (release builds power off)
```

Kids mode (Settings > Kids Mode;
[docs/ts17/kids-mode.md](docs/ts17/kids-mode.md)). A locked player keeps
the keys above where its short list of screens has them; hold play/pause
(context menu) and hold next (quickscreen) do nothing, and on Now Playing
hold play/pause shows Shuffle and Repeat only.

```mermaid
stateDiagram-v2
    direction LR
    state "Normal player" as Normal
    state "Kid's player, locked" as Locked
    state "Parent session (everything, until power off)" as Parent
    Normal --> Locked: Settings > Kids Mode > Turn On Kids Mode (new PIN, restarts)
    Locked --> Parent: Vol+ and play/pause held 2 s, then the PIN
    Parent --> Locked: off and on, Lock Now, or the same hold
    Parent --> Normal: Settings > Kids Mode > Turn Off Kids Mode (restarts)
    Locked --> Normal: kids/state.cfg deleted on the card (forgotten PIN)
```

Details and the one-line recovery recipes:
[docs/ts17/test-plan-k10.md](docs/ts17/test-plan-k10.md) (section 0) and
[tools/ts17/README.md](tools/ts17/README.md).

## Building, flashing, voice

These steps run on Windows (portable MSYS2, Arm GNU 15.2). The commands
are in [CLAUDE.md](CLAUDE.md) under "Build" and "Flash", and the tools in
[tools/ts17/](tools/ts17/README.md):

1. Configure as upstream's release does (`--target=ts17 --ram=4
   --type=N`, `TS17_RECOVERY_WATCHDOG`), then `make -k`.
2. Make the card tar with `tools/ts17/fulltar.sh` and the voice files with
   `tools/ts17/voice/make-voice.sh`. The voice tools come from
   `voice/get-kokoro.sh` (checksum-pinned downloads).
3. Stage the card folder with `tools/ts17/stagecard.sh`.
4. Make the image with `tools/ts17/mkimage.sh`. It checks that the image
   leaves the pinned rescue stub intact and drops the stub's sector.
5. Flash it at NOR 0x15000 from download mode with `flashsync.sh` or
   `flashmigrate.sh`.

GitHub Actions (`release` builds the YP3 and TS17 packages, `rockstick`
the UEFI port) runs only for a pull request with the `run-ci` label, or a
manual run: Actions minutes are limited. Nothing builds on a push.
Upstream builds every push and pull request, and publishes a release from
each push to master. Here a release comes only from a manual run on
master.

## Upstream

- Upstream is synced with `git merge upstream/master`. Last sync:
  `8e6f7061fd` (upstream's 2026-12-28), merged 2027-01-01 for k15.
- The fork's changes stay behind defines where practical, so merges stay
  easy. On a merge, keep the fork's CI triggers (the `run-ci` label) in
  `.github/workflows/`.
- Contributions back follow upstream's clean-room rule (`AGENTS.md`): bug
  reports and hardware facts go as issues; code goes as a PR only when a
  fresh session that never read stock firmware writes it.
- Most of this fork's work stays here: the owner's features and
  preferences aren't for upstream. Only a genuine hardware finding on a
  player upstream supports is a candidate, and the owner decides.
- Upstream takes only player-specific changes, and the owner writes every
  PR description and issue (upstream's rule since 2026-12-18, no LLM text).
- What is worth sending, and how:
  [docs/ts17/upstream-suggestions.md](docs/ts17/upstream-suggestions.md).
- Nothing goes upstream without the owner's go.
