# Kids mode

Kids mode makes a TS17 a kid's player: a short main menu, a few plugins, no
settings, nothing that deletes or renames. A parent gets the whole player
back with a PIN. It is in every build of this fork since k13
(`HAVE_KIDS_MODE` in `firmware/export/config/ts17.h`); a player that never
turns it on behaves as before.

New to it? Read the tour with pictures first:
[kids-mode-guide.md](kids-mode-guide.md).

Decided with the owner on 2026-12-24: one firmware for the owner's player
and the kids' players, for kids of about 6 to 8 who can read, a strict
allow-list, and the choices below. This file is the reference for what a
locked player may do. `.claude/skills/kids-mode-check` checks every change
against it.

## Words

- **Kid's player**: a player with kids mode turned on. It has its own
  settings and resume files, and it starts locked.
- **Locked**: the kid's state. Everything in "What a locked player
  allows" applies.
- **Parent session**: after the right PIN. The player behaves as any
  player of this fork until it is turned off; settings changed in it are
  the kid's player's settings.

## For the parent

Every path starts at the main menu of a player that is not locked.

| To | Do |
|---|---|
| Make this a kid's player | Settings > Kids Mode > **Turn On Kids Mode**. The first time it asks for a new PIN twice, then restarts, locked. |
| Open a parent session | Hold **Vol+, then play/pause as well, both for 2 s** on any menu, list, Now Playing, the radio or the recording screen (not inside a plugin). Vol+ first, so that play/pause held alone doesn't open a menu; the volume may rise a step meanwhile. Enter the PIN. "Parent mode until power off" shows, and the main menu is the full one. |
| Lock again | Turn the player off and on, or Settings > Kids Mode > **Lock Now**, or the same 2 s hold. |
| Change the PIN | Settings > Kids Mode > **Change PIN** |
| See or shorten the plugin list | Settings > Kids Mode > **Allowed Plugins**. Play/pause on a plugin takes it off the list. |
| Add a plugin, or take one off | Settings > Kids Mode > **Add or Remove Plugin**: browse to it and choose it. 24 at most. |
| Set bedtime | Settings > Kids Mode > **Bedtime Lock**, **Bedtime Start**, **Bedtime End** (15 min steps). It follows the player's clock: Settings > Time & Date. |
| Change the volume cap | Settings > Sound Settings > **Maximum Volume Limit**, in a parent session |
| Go back to the golden defaults | Settings > Kids Mode > **Reset Kids Mode to Defaults**. The player restarts; its settings, resume point, plugin list and bedtime are the golden ones again. The PIN stays. |
| Make it a normal player again | Settings > Kids Mode > **Turn Off Kids Mode**. It restarts with the normal settings file; the kid's settings stay on the card for next time. |
| Load music, or flash | Open a parent session **first**, then plug in. A locked player only charges. |

**The PIN** is four ring keys: M, Back, previous, next or play/pause, in
any mix. On/off or a Vol key leaves the prompt; so do 10 s without a key.
After three wrong PINs the prompt stays away for a minute.

**Forgot the PIN**: take the microSD out and open it in a card reader.
`/.rockbox/kids/state.cfg` has the PIN as letters (M, B = Back, P =
previous, N = next, O = play/pause). Deleting that file turns kids mode
off and forgets the PIN. A kid who can do this can leave kids mode; that
was accepted for this age.

**Flashing a kid's player**: the flash scripts update the card over USB
after the new firmware starts, and the new firmware starts locked. Open a
parent session and replug when the script waits for the card. Until the
card is updated after a build with a new module ID, music and plugins
don't start.

## What a locked player allows

Anything not listed here is refused. That is the rule for new features
too: they stay out of kids mode until someone adds them here and in the
code.

### Main menu

In this order, whatever the settings' main menu order is:

1. **Files**
2. **Now Playing** (Resume Playback when nothing plays)
3. **Recording**
4. **FM Radio**
5. **Bluetooth**
6. **Plugins**

No Database, Settings, Playlists, System, Shortcuts or Recent Bookmarks.
Power off is the on/off key held 2 s, as always.

### Keys and screens

| Screen | Works | Does nothing |
|---|---|---|
| Menus and lists | M and Back move, next or play/pause opens, previous goes back, hold previous is the main menu, on/off is Now Playing, Vol+ and Vol- | hold play/pause (context menu), hold next (quickscreen) |
| Files | folders, music files and playlists; play/pause or next plays | every other file type, hidden and system files and folders (`/.rockbox` too), the context menu (delete, rename, properties, playlist actions) |
| Now Playing | play/pause, previous and next (held: seek), Vol+ and Vol-, M (main menu), Back (files), hold Back (stop), on/off (screen off) | hold M (playlist view), track info, pitch, bookmarks |
| Now Playing, hold play/pause | a menu with **Shuffle** and **Repeat** only | the full Now Playing menu (sound settings, playlist, delete) |
| FM Radio | tune and seek, play/pause (mute), M (presets; hold: scan or preset mode), Vol+ and Vol-, Back and on/off (leave), hold Back (radio off) | hold play/pause (the radio menu: auto-scan, add, edit and remove presets, radio settings) |
| Recording | play/pause (start, pause), M and Back (pick a value), previous and next (change it), hold M (new file), hold previous or on/off (leave) | hold play/pause (recording settings) |
| Bluetooth | Bluetooth on or off, status, Paired Devices (choosing one connects), Disconnect | Scan and Connect, Forget, Auto-Connect |
| Plugins | one flat list of the allowed plugins; outside bedtime | Games, Applications, Demos; any other plugin, from anywhere (viewers, shortcuts, start screen) |
| Dark screen | as on any player of this fork (first key lights it; media keys with a track loaded) | |
| Keyboard | all its keys. Nothing in the kids' menus opens it; an allowed plugin may, and it must be possible to leave | |

A plugin reads the keys itself, so inside an allowed plugin all its own
keys work, and the PIN hold does not. A plugin's own menu follows the menu
row above.

### Plugins and bedtime

The allowed list is per player (`/.rockbox/kids/plugins.txt`); until a
parent changes it, the golden list applies: 2048, clock, stopwatch,
countdown_timer, lamp, starfield.

During bedtime (golden: 19:00 to 06:30) Plugins shows "Plugins are closed
until morning" and no plugin starts. Since k14 the `/Music` folder is
closed too: Files doesn't list it, and a track from it stops within a
second, whether it was playing when bedtime began, resumed, or reached by
a playlist (no message: a new string would mean new modules for the whole
card). Everything outside `/Music` plays: podcasts, audiobooks,
recordings. Radio and Bluetooth go on. A plugin already running when bedtime starts keeps running until it
is left. Bedtime needs the clock; this fork's unset clock starts at
2027-01-01 00:00, so set it.

### Sound and power

From the golden settings, changeable in a parent session: screen off
after 60 s, volume cap
-2 dB (Vol+ stops there; the TS17 is not loud, so the cap is near the top
of its range, which ends at 0), volume -20 dB at first start, idle power off
after 5 minutes, start at the main menu, shuffle off, repeat all.

### USB

A locked player plugged into a computer only charges and keeps working:
no drive, no USB screen, so no download-mode or charge-only holds, and a
key held while plugging in doesn't swap the mode. The rescue stub's own
check (USB power and on/off held through the start) still reaches
download mode; it is outside Rockbox and stays as the recovery path.

## Files

On the card:

| File | What | Written by |
|---|---|---|
| `/.rockbox/kids/state.cfg` | this player: kids mode on or off, PIN, bedtime | the player |
| `/.rockbox/kids/plugins.txt` | this player's allowed plugins | the player |
| `/.rockbox/kids_config.cfg` | a kid's player's settings (as `config.cfg`) | the player |
| `/.rockbox/.kids_resume.cfg` | a kid's player's resume point and volume | the player |
| `/.rockbox/kids/default.cfg` | golden settings and bedtime | the build (`stagecard.sh`) |
| `/.rockbox/kids/plugins.default` | golden plugin list | the build |

In git, the golden files are `tools/ts17/kids/default.cfg` and
`tools/ts17/kids/plugins.default`. They are kept by hand: when a player's
list or settings are the ones to keep, copy them there (a plugin list as
it is; settings as the lines that matter from `kids_config.cfg`).

A kid's player uses `default.cfg` as its settings while it has no
`kids_config.cfg`: at its first start as a kid's player and after a
reset. Its first settings change writes `kids_config.cfg`, and from then
on a new `default.cfg` on the card changes nothing until the next reset.
The plugin list works the same way with `plugins.txt`.

`cardmigrate.sh` carries the four player files to a new `.rockbox`;
`flashsync.sh` leaves them alone.

## How it is built

All of it is behind `HAVE_KIDS_MODE`. The logic is in `apps/kids_mode.c`;
the other files only ask it. Each hook is marked `#ifdef HAVE_KIDS_MODE`
or calls `kids_locked()`.

| File | Hook | Enforces |
|---|---|---|
| `apps/kids_mode.c` | `kids_filter_action()` | the allowed actions (a `switch`; `default` is refused); the PIN hold |
| | `kids_plugin_allowed()` | the plugin list and bedtime |
| | `kids_screen_allowed()` | the main-menu screens that may open |
| | `kids_plugins_screen()`, `kids_onplay()` | the kids' Plugins list; Shuffle and Repeat |
| | `kids_settings_file()` | which settings and resume files are in use |
| `apps/action.c` | `get_action()` | every action passes the filter |
| `apps/plugin.c` | `plugin_load()` | every plugin start passes the list, wherever it comes from |
| `apps/root_menu.c` | `root_menu_kids()`, the loop in `root_menu()`, `load_screen()` | the kids' main menu; refused screens go to the main menu; Plugins opens the kids' list |
| `apps/menu.c` | `do_menu()` | open menus end when the lock changes |
| `apps/onplay.c` | `onplay()` | no context menu; Now Playing gets Shuffle and Repeat |
| `apps/filetree.c` | `ft_load()` | music, playlists and folders only; nothing hidden |
| `apps/settings.c` | file names, `settings_load()` | the kid's settings files; the golden settings |
| `apps/menus/bluetooth_menu.c` | `parent_only()`, `needs_power_parent()`, `paired_devices()` | no scan, forget or auto-connect |
| `apps/menus/main_menu.c` | `main_menu_` | Settings > Kids Mode |
| `apps/main.c` | `init()` | `kids_init()` before the settings load |
| `firmware/usb.c` | `usb_charge_lock()` | charge only |

Three gates catch what the menus don't show: the action filter (keys),
`plugin_load()` (plugins) and the main menu loop (screens). A new way to
reach something has to get past them, which is why new features are
closed by default.

Kids mode on or off is read once at start, because the settings files in
use depend on it. Turning it on or off, and the reset, therefore restart
the player. Locking and unlocking do not.

## Limits

- The PIN hold doesn't work inside a plugin: leave the plugin first.
- Unlocking while plugged in doesn't bring up the drive: replug.
- A screen that was open when a parent session ended stays until it is
  left, if it is not a menu, Now Playing, the radio, recording or the
  file browser; what it can do is already limited by the filter.
- Voice menus speak the kids mode strings only after the voice files are
  rebuilt for the build (as for any new string).
- Not for upstream: this is the owner's feature.
