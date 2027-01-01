# Kids mode: what it is and what it does

Kids mode turns a TS17 running this fork into a kid's player. The kid gets
music, stories, the radio, a recorder and a few games. They do not get
settings, menus that delete or rename, or anything else that could leave
the player in a state a parent has to fix. A parent gets the whole player
back with a key hold and a PIN.

It is in every build since k13, and off until you turn it on: a player
that never uses it behaves like any other player of this fork.

This page is the tour. The exact rules, the files on the card and how it
is built are in the reference, [kids-mode.md](kids-mode.md).

The screens below are drawings of the TS17's screen with the wording the
build shows, not photographs (`tools/ts17/kids/screens.js` draws them).
Folder names in Files are an example.

## At a glance

| Feature | What the kid has |
|---|---|
| [Main menu](#the-main-menu) | Six items: Files, Now Playing, Recording, FM Radio, Bluetooth, Plugins |
| [Files](#files-and-playing) | The whole card, but only folders, music and playlists |
| [Now Playing](#files-and-playing) | Play, pause, skip, seek, volume; a menu of Shuffle and Repeat |
| [Plugins](#plugins) | Only the ones a parent allows; six to start with |
| [Bedtime](#bedtime) | From 19:00 to 06:30: no plugins, nothing from the Music folder |
| [Volume](#volume-screen-and-power) | A cap a kid can't raise; a quiet first start |
| [USB](#usb) | Charging only |
| [Parent PIN](#the-parent-pin) | Vol+ and play/pause held 2 s, then four ring keys |
| [Settings](#for-the-parent) | The kid's own, kept apart from a normal player's; one reset back to your defaults |

## The main menu

<img src="img/kids/main-menu.svg" width="210" alt="The main menu of a locked player">

A locked player starts here at every power on. There is no Settings,
Database, Playlists, System or Shortcuts item, and no way to reach them:
the keys that open context menus and the quickscreen do nothing.

- **Files**: the card.
- **Resume Playback / Now Playing**: back to what was playing.
- **Recording**: the recorder. Its settings menu is closed.
- **FM Radio**: the radio and its presets. Its menu is closed.
- **Bluetooth**: on, off, and connecting to a headphone that is already
  paired. Scanning for new devices and forgetting one need a parent.
- **Plugins**: the allowed list.

## Files and playing

| By day | At bedtime | Now Playing's menu |
|---|---|---|
| <img src="img/kids/files-day.svg" width="210" alt="Files by day"> | <img src="img/kids/files-bedtime.svg" width="210" alt="Files at bedtime, without Music"> | <img src="img/kids/now-playing-menu.svg" width="210" alt="Shuffle and Repeat"> |

Files shows folders, music files and playlists, and nothing else: no
`.rockbox` folder, no settings files, no pictures or text. Nothing can be
deleted, renamed or moved.

On Now Playing the kid can play and pause, skip, seek and change the
volume. The menu key gives two choices, Shuffle and Repeat. Pitch,
bookmarks, the playlist view and track information are closed.

## Plugins

| The kid's list | At bedtime |
|---|---|
| <img src="img/kids/plugins.svg" width="210" alt="The allowed plugins"> | <img src="img/kids/plugins-bedtime.svg" width="210" alt="Plugins are closed until morning"> |

Plugins is one short list instead of the usual folders of several hundred.
It starts as 2048, a clock, a stopwatch, a countdown timer, a lamp and a
starfield. Any other plugin is refused, however it is started.

A parent adds and removes plugins on the player (Settings > Kids Mode >
Add or Remove Plugin), up to 24.

## Bedtime

Between Bedtime Start and Bedtime End, by the player's clock:

- Plugins is closed.
- The `/Music` folder is not listed, and a track from it stops within a
  second, including one that was already playing when bedtime began.
- Podcasts, audiobooks and recordings, in their own folders, still play.
  So do the radio and Bluetooth.

It starts as 19:00 to 06:30. A parent changes the times in 15 minute
steps, or turns bedtime off. Bedtime needs the clock to be set (Settings >
Time & Date).

## Volume, screen and power

A kid's player starts with these, and a parent can change each one in a
parent session:

| Setting | Starts as |
|---|---|
| Loudest volume | -2 dB (the TS17 is not loud) |
| Volume at first start | -20 dB |
| Screen off with no key | after 60 s |
| Power off when idle | after 5 min |
| Repeat | all |
| Shuffle | off |

## USB

A locked player only charges from USB. It does not appear as a drive, so a
kid can't reach the card from a computer. To load music, open a parent
session first, then plug in.

## The parent PIN

| Asking | After the right PIN |
|---|---|
| <img src="img/kids/pin.svg" width="210" alt="The PIN prompt"> | <img src="img/kids/parent-session.svg" width="210" alt="Parent mode until power off"> |

1. Press Vol+, then play/pause, and hold both for 2 seconds. It works on
   any screen except inside a plugin.
2. Enter the PIN: four presses of the ring's keys (M, Back, previous,
   next, play/pause).

The right PIN opens a **parent session**: the whole player, as this fork
normally is, until it is turned off. At the next power on it is locked
again. Three wrong PINs pause the prompt for a minute.

If the PIN is forgotten, put the card in a computer and delete
`/.rockbox/kids/state.cfg`. That turns kids mode off; nothing else is
lost.

## For the parent

<img src="img/kids/settings-kids-mode.svg" width="210" alt="Settings > Kids Mode">

Everything is in **Settings > Kids Mode**:

| Item | Does |
|---|---|
| Turn On / Turn Off Kids Mode | Makes this a kid's player, or a normal one again. The first time, it asks for a new PIN. The player restarts. |
| Lock Now | Ends the parent session without a power off. |
| Change PIN | A new four-key PIN. |
| Allowed Plugins | Shows the kid's list. |
| Add or Remove Plugin | Pick any plugin to put it on the list or take it off. |
| Bedtime Lock, Bedtime Start, Bedtime End | Bedtime on or off, and its times. |
| Reset Kids Mode to Defaults | Puts the kid's settings, plugin list and bedtime back to the golden ones. The PIN stays. The player restarts. |

A kid's player keeps its own settings, apart from a normal player's, so
turning kids mode off brings your own settings back as you left them.

The **golden defaults** are two small files kept in this repository
(`tools/ts17/kids/default.cfg` and `plugins.default`) and copied to the
card with each build. A kid's player starts from them, and returns to them
on a reset, so every kid's player can be put back to the same known state.

## What is not in it yet

- The PIN hold does not work inside a plugin: leave the plugin first.
- There is no daily play time limit; bedtime is the only clock rule.
- The radio is not closed at bedtime.
- Music stopped by bedtime stops without a message.

## Keeping this page current

When kids mode gains or loses a feature: update this page and the
reference, change `tools/ts17/kids/screens.js` if a screen's wording or
list changed, and run it (`node tools/ts17/kids/screens.js`) to redraw the
pictures.
