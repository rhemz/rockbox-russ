#!/bin/bash
# check.sh : is kids mode (docs/ts17/kids-mode.md) still whole in this tree?
# Run from anywhere, in Git Bash or MSYS2 bash, after any change to the
# core and after every upstream merge (.claude/skills/kids-mode-check).
#
# 1. Every hook is still where kids mode needs it.
# 2. Every action in apps/action.h and every screen in apps/root_menu.h is
#    either allowed on a locked player (apps/kids_mode.c) or on the
#    "refused, looked at" lists below. A name on neither list is new:
#    decide whether a kid may have it, then add it to kids_mode.c or here.
# 3. For reading: where plugins are started and where the settings files
#    are named, the places a new path around kids mode would show up.
#
# 4. The golden files name settings the code reads and plugins this tree
#    builds; the golden bedtime is the code's own.
# 5. logictest.sh: the PIN's form, the bedtime window, what counts as
#    Music and the plugin list's names, compiled and run on the PC.
#
# Exit status 1 if a hook is missing, a name is on neither list, a golden
# file is wrong or the logic test fails.
R=$(cd "$(dirname "$0")/../../.." && pwd)
cd "$R" || exit 2
bad=0

hook() {    # hook FILE PATTERN WHAT
    if ! tr -d '\r' < "$1" | grep -q -- "$2"; then
        echo "MISSING  $1: $3"; bad=1
    fi
}
echo "== hooks"
hook firmware/export/config/ts17.h '^#define HAVE_KIDS_MODE'   "the define"
hook apps/SOURCES                 '^kids_mode\.c'              "kids_mode.c in the build"
hook apps/features.txt            '^kids_mode'                 "the strings' feature"
hook apps/action.c                'kids_filter_action(context, action)' "get_action() filters"
hook apps/plugin.c                'kids_plugin_allowed(plugin)' "plugin_load() asks"
hook apps/root_menu.c             'kids_screen_allowed(next_screen)' "the main menu loop asks"
hook apps/root_menu.c             'kids_plugins_screen()'      "Plugins opens the kids' list"
hook apps/root_menu.c             'root_menu_kids_loaded();'   "the kids' menu survives a settings load"
hook apps/root_menu.c             'kids_menu_restarted();'     "the main menu is rebuilt"
hook apps/menu.c                  'kids_menu_restart()'        "menus end when the lock changes"
hook apps/onplay.c                'kids_onplay(from_context)'  "no context menu"
hook apps/filetree.c              'kids_locked() && \*c->dirfilter' "the file filter"
hook apps/filetree.c              'kids_bedtime_hides('       "no Music folder at bedtime"
hook apps/settings.c              'kids_settings_file(KIDS_FILE_CONFIG)' "the kid's settings files"
hook apps/settings.c              'kids_defaults_file()'       "the golden settings load"
hook apps/main.c                  'kids_init();'               "kids_init() before settings_load()"
hook apps/menus/main_menu.c       '&kids_menu,'                "Settings > Kids Mode"
hook apps/menus/bluetooth_menu.c  'needs_power_parent, Icon'   "no Bluetooth scan"
hook apps/menus/bluetooth_menu.c  'parent_only);'              "no Bluetooth auto-connect setting"
hook apps/menus/bluetooth_menu.c  'if (kids_locked()) {'       "no Bluetooth forget"
hook firmware/usb.c               'if (usb_charge_locked)'     "charge only"
hook tools/ts17/stagecard.sh      'kids/default.cfg'           "the golden files reach the card"
hook tools/ts17/cardmigrate.sh    'kids_config.cfg'            "the kid's files are carried"
# main.c: kids_init() must come before the settings load it steers
if [ "$(tr -d '\r' < apps/main.c | grep -n 'kids_init();\|^    settings_load();' |
        tail -2 | head -1 | grep -c kids_init)" != 1 ]; then
    echo "MISSING  apps/main.c: kids_init() directly before settings_load()"; bad=1
fi
[ $bad = 0 ] && echo "all present"

# Actions a locked player does not get, each looked at. Prefixes end in _.
REFUSED_ACTIONS="
ACTION_TOUCHSCREEN ACTION_TOUCHSCREEN_MODE ACTION_TOUCHSCREEN_IGNORE
ACTION_STD_CONTEXT ACTION_STD_QUICKSCREEN ACTION_STD_KEYLOCK ACTION_STD_REC
ACTION_STD_HOTKEY
ACTION_WPS_PITCHSCREEN ACTION_WPS_ID3SCREEN ACTION_WPS_QUICKSCREEN
ACTION_WPS_VIEW_PLAYLIST ACTION_WPS_LIST_BOOKMARKS ACTION_WPS_CREATE_BOOKMARK
ACTION_WPS_REC ACTION_WPSAB_SINGLE ACTION_WPS_ABSETA_PREVDIR
ACTION_WPS_ABSETB_NEXTDIR ACTION_WPS_ABRESET ACTION_WPS_HOTKEY
ACTION_TREE_HOTKEY
ACTION_FM_MENU ACTION_FM_RECORD ACTION_FM_FREEZE ACTION_FM_RECORD_DBLPRE
ACTION_REC_LCD ACTION_REC_F2 ACTION_REC_F3
ACTION_REQUEST_MENUITEM ACTION_EXIT_MENUITEM ACTION_EXIT_AFTER_THIS_MENUITEM
ACTION_ENTER_MENUITEM
ACTION_SETTINGS_INCBIGSTEP ACTION_SETTINGS_DECBIGSTEP ACTION_SETTINGS_SET
ACTION_BMS_DELETE
ACTION_KBD_MORSE_INPUT ACTION_KBD_MORSE_SELECT
ACTION_QS_ ACTION_PS_ ACTION_TOUCH_ ACTION_USB_HID_
"
# Screens a locked player does not open. GO_TO_ROOT and below (previous,
# USB) pass; GO_TO_ROOTITEM_CONTEXT is refused by name in kids_mode.c.
REFUSED_SCREENS="
GO_TO_DBBROWSER GO_TO_MAINMENU GO_TO_RECENTBMARKS GO_TO_TIMESCREEN
GO_TO_PLAYLISTS_SCREEN GO_TO_PLAYLIST_VIEWER GO_TO_SYSTEM_SCREEN
GO_TO_SHORTCUTMENU
"
PASSING_SCREENS="
GO_TO_ROOTITEM_CONTEXT GO_TO_PREVIOUS_MUSIC GO_TO_PREVIOUS_BROWSER
GO_TO_PREVIOUS GO_TO_ROOT
"

listed() {  # listed NAME LIST : NAME is in LIST, by name or by prefix
    local n
    for n in $2; do
        case $n in
        *_) [ "${1#"$n"}" != "$1" ] && return 0 ;;
        *)  [ "$1" = "$n" ] && return 0 ;;
        esac
    done
    return 1
}
kids_cases=$(tr -d '\r' < apps/kids_mode.c |
             grep -o 'case \(ACTION\|GO_TO\)_[A-Z0-9_]*' | sed 's/case //' | sort -u)

echo "== actions (apps/action.h)"
new=0; allowed=0; refused=0
for a in $(tr -d '\r' < apps/action.h |
           sed -n 's/^ *\(ACTION_[A-Z0-9_]*\)[ ,=].*/\1/p' | sort -u); do
    case $a in ACTION_USB_HID_FIRST|ACTION_USB_HID_LAST) continue ;; esac
    if listed "$a" "$kids_cases"; then allowed=$((allowed + 1))
    elif listed "$a" "$REFUSED_ACTIONS"; then refused=$((refused + 1))
    else echo "NEW      $a: on neither list"; new=1; fi
done
echo "$allowed allowed, $refused refused"

echo "== screens (apps/root_menu.h)"
for s in $(tr -d '\r' < apps/root_menu.h |
           sed -n 's/^ *\(GO_TO_[A-Z0-9_]*\)[ ,=].*/\1/p' | sort -u); do
    if listed "$s" "$kids_cases" || listed "$s" "$REFUSED_SCREENS" ||
       listed "$s" "$PASSING_SCREENS"; then :
    else echo "NEW      $s: on neither list"; new=1; fi
done
[ $new = 0 ] && echo "none new"

# 4. The golden files (tools/ts17/kids) say what the code can read: a
#    misspelt setting name is skipped without a word on the player.
echo "== golden files"
G=tools/ts17/kids
gold=0
while IFS=: read -r name value; do
    case $name in
    "kids "*)
        grep -q "strcasecmp(name, \"$name\")" apps/kids_mode.c ||
            { echo "UNKNOWN  $G/default.cfg: \"$name\" (not read by kids_mode.c)"; bad=1; } ;;
    *)
        grep -q "\"$name\"" apps/settings_list.c ||
            { echo "UNKNOWN  $G/default.cfg: \"$name\" (not a setting)"; bad=1; } ;;
    esac
    gold=$((gold + 1))
done < <(tr -d '\r' < $G/default.cfg | grep -v '^ *#' | grep ':')
# the bedtime a player has with no golden file is the golden file's
mins() { local h=${1%%:*} m=${1##*:}; echo $((10#$h * 60 + 10#$m)); }
code() { tr -d '\r' < apps/kids_mode.c | sed -n "s/^#define $1  *(\(.*\))\$/\1/p" |
         { read -r e; echo $((e)); }; }
for w in start end; do
    g=$(tr -d '\r' < $G/default.cfg | sed -n "s/^kids bedtime $w: *//p")
    W=$(echo $w | tr a-z A-Z)
    if [ -z "$g" ] || [ "$(mins "$g")" != "$(code BEDTIME_$W)" ]; then
        echo "DIFFERS  bedtime $w: $G/default.cfg \"$g\", kids_mode.c BEDTIME_$W"; bad=1
    fi
done
# every golden plugin is one this tree builds, and fits the list
max=$(tr -d '\r' < apps/kids_mode.c | sed -n 's/^#define MAX_PLUGINS  *\([0-9]*\).*/\1/p')
len=$(tr -d '\r' < apps/kids_mode.c | sed -n 's/^#define PLUGIN_NAME_MAX  *\([0-9]*\).*/\1/p')
n=0
for p in $(tr -d '\r' < $G/plugins.default | grep -v '^ *#'); do
    n=$((n + 1)); b=${p##*/}
    [ ${#p} -lt "$len" ] || { echo "TOO LONG $G/plugins.default: $p"; bad=1; }
    case $p in games/*|apps/*|demos/*|viewers/*) ;;
    *) echo "UNKNOWN  $G/plugins.default: $p (no such plugin folder)"; bad=1 ;; esac
    grep -q "^$b,${p%%/*}\$" apps/plugins/CATEGORIES ||
        { echo "UNKNOWN  $G/plugins.default: $p (not in apps/plugins/CATEGORIES)"; bad=1; }
    [ -e "apps/plugins/$b.c" ] || [ -d "apps/plugins/$b" ] ||
        { echo "UNKNOWN  $G/plugins.default: $p (no source in apps/plugins)"; bad=1; }
done
[ "$n" -le "$max" ] || { echo "TOO MANY $G/plugins.default: $n plugins, $max fit"; bad=1; }
echo "$gold settings, $n plugins looked at"

# 5. The parts that need no player, run here.
echo "== logic (tools/ts17/kids/logictest.sh)"
bash tools/ts17/kids/logictest.sh || bad=1

echo "== to read: plugin starts (each goes through plugin_load(), which asks)"
grep -rn --include='*.c' 'plugin_load(\|lc_open(' apps |
    grep -v '^apps/plugins/\|^apps/plugin.c' | sed 's/^/  /'
echo "== to read: settings file names outside settings.c and kids_mode.c"
grep -rn --include='*.c' --include='*.h' 'CONFIGFILE\|RESUMEFILE' apps firmware/export |
    grep -v '^apps/settings.c\|^apps/kids_mode\.[ch]\|^apps/plugins/\|rbpaths.h' |
    sed 's/^/  /'
echo "== to read: main menu items (apps/root_menu.c menu_table); the kids' are root_menu_kids()'s"
tr -d '\r' < apps/root_menu.c | sed -n '/^static struct menu_table menu_table/,/^};/p' |
    grep -o '"[a-z_]*"' | tr '\n' ' '; echo

if [ $bad = 1 ] || [ $new = 1 ]; then
    echo "KIDS MODE CHECK: FAILED"; exit 1
fi
echo "KIDS MODE CHECK: OK"
