---
name: kids-mode-check
description: Check a change against kids mode in this Rockbox fork (rockbox-russ). Use before committing any change to apps/, firmware/, the TS17 keymap or config, the language file or tools/ts17, and after every merge from upstream. Finds new keys, actions, menus, screens, plugins, file types, settings files or USB paths that a locked kid's player would wrongly get or wrongly lose, and says what to update.
---

# Kids mode check

Kids mode (`docs/ts17/kids-mode.md`) locks a kid's player to an allow-list.
New code is closed to a locked player by default, so most changes need
nothing. This check finds the ones that do:

- a change that opens a way around the lock;
- a change that takes away something a kid is meant to have;
- a new feature the owner may want kids to have (a question for the owner,
  never a decision to make alone).

Read `docs/ts17/kids-mode.md` first: "What a locked player allows" is the
specification and "How it is built" lists every hook.

## Steps

1. **Get the change.** A branch: `git diff master...HEAD`. An upstream
   merge: `git diff ORIG_HEAD HEAD` after it, or `git diff
   HEAD...upstream/master` before it. List the files touched.

2. **Run the script** from the repo root, in MSYS2 bash (Git Bash has no
   host compiler: the logic test is then skipped, and says so):

   ```sh
   bash tools/ts17/kids/check.sh
   ```

   - `MISSING`: a hook is gone, usually from a merge conflict or an
     upstream rewrite of that function. Put it back (the table in
     `kids-mode.md` says what each one enforces) and read the function
     again: the hook must still see every path through it.
   - `NEW`: an action or screen on neither list. It is refused on a locked
     player until listed. Decide with the questions in step 3, then add it
     to the `switch` in `apps/kids_mode.c` (allowed) or to the refused
     list in `check.sh`.
   - `UNKNOWN`, `DIFFERS`, `TOO LONG`, `TOO MANY`: a golden file
     (`tools/ts17/kids/default.cfg`, `plugins.default`) names a setting
     the code no longer reads, a plugin this tree no longer builds, or a
     bedtime other than `kids_mode.c`'s own. Fix the file or the code;
     the staged card folder and each kid's card need the new file.
   - `FAILED line N` from `logictest.sh`: the PIN's form, the bedtime
     window, what counts as Music or a plugin's name on the list no
     longer behaves as the test says. If the change was meant, change
     the test with it and say so in the summary.
   - The "to read" lists show plugin starts, settings file names and main
     menu items. Compare them with the diff.

3. **Ask these of the diff.** Answer each with the code, not from memory.

   | The change touches | Question |
   |---|---|
   | `apps/keymaps/keymap-ts17.c` | Does a key now give an *allowed* action on a screen where that action does something new? The filter is by action, not by key: an allowed action reused for a new purpose passes. |
   | Any screen's action `switch` (`wps.c`, `tree.c`, `radio.c`, `recording.c`, `list.c`, `menu.c`, a new screen) | Does an allowed action (`ACTION_STD_OK`, `ACTION_STD_MENU`, `ACTION_SETTINGS_INC`, ...) now open a menu, a setting, a delete or a rename? `ACTION_STD_MENU` is already refused on the radio and the recording screen for this reason. |
   | `apps/root_menu.c`, `apps/root_menu.h` | A new main menu item or `GO_TO_` screen? Is `root_menu_kids()`'s list still the six agreed items? Does anything reach a screen without passing the loop in `root_menu()`? |
   | `apps/plugin.c`, anything that starts plugins | Does every start still go through `plugin_load()` after the `kids_plugin_allowed()` line? A new loader function, a TSR path or a direct `lc_open()` is a way around. |
   | Plugins themselves | Was a plugin on the golden list (`tools/ts17/kids/plugins.default`) renamed, moved between folders or removed? Does an allowed plugin now start other plugins, browse files or change settings? |
   | `apps/filetree.c`, `apps/filetypes.c`, `apps/tree.c` | Can a locked player now list or open something other than folders, music and playlists? Does opening a playlist now offer editing? |
   | `apps/onplay.c`, context menus | Is there a context menu that doesn't come through `onplay()` or `ACTION_STD_CONTEXT`? |
   | `apps/settings.c`, `apps/settings_list.c` | Are the settings and resume files still named only through `CONFIGFILE`/`RESUMEFILE` in `settings.c`? Was a setting in `tools/ts17/kids/default.cfg` renamed or its values changed? Is there a new settings file a kid's player should keep apart, or that `cardmigrate.sh` should carry? |
   | `apps/menus/bluetooth_menu.c`, the radio's or recording's menus | A new item a kid would see? Bluetooth's menu is shown to a locked player: new items need `parent_only` unless the owner wants them. |
   | `firmware/usb.c`, the USB screen, `button-ts17.c` | Can a locked player become a drive or reach download mode from Rockbox? |
   | `apps/main.c`, start-up | Does `kids_init()` still run before `settings_load()`, with the card mounted? Is there a new start-up path (autostart, alarm, resume) that opens a screen or plugin before the main menu loop? |
   | `apps/lang/english.lang`, `apps/features.txt` | New kids mode strings need the `kids_mode` feature; any string change means new voice files. |
   | Power, clock | Bedtime reads the clock (`get_time()`); the idle power off and volume cap are settings. Did their behaviour change? |

4. **Think about the kid, not only the lock.** If the change adds
   something a 6 to 8 year old would use (a new player screen, a plugin, a
   Bluetooth or radio feature), put it to the owner as a question: "k14
   adds X; should a locked player have it?" The default is no.

5. **Update what the answer needs**, in the same change:
   - `apps/kids_mode.c` and its hooks;
   - `docs/ts17/kids-mode.md` (the allowed lists and the hook table);
   - `tools/ts17/kids/check.sh` (hooks and refused lists);
   - `tools/ts17/kids/default.cfg` and `plugins.default`;
   - the build's test plan: add a kids mode check for what changed;
   - `README.md` when a locked player's behaviour changed.

6. **Report** in the summary and the pull request, one of:
   - "Kids mode: checked, no effect" (say what you checked);
   - "Kids mode: updated" with what and why;
   - "Kids mode: question for the owner" with the question.

## Rules

- A locked player gets only what is listed. Never widen a list to make a
  change work; ask the owner.
- Keep the logic in `apps/kids_mode.c`. A hook in another file is one
  `#ifdef HAVE_KIDS_MODE` block or a `kids_locked()` test, so upstream
  merges stay easy.
- Kids mode is the owner's feature: nothing of it goes upstream.
- The hardware check is the owner's: a locked player's tests need key
  presses, so they go in the test plan and run on the owner's "go".
