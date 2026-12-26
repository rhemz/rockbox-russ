/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Kids mode (docs/ts17/kids-mode.md).
 *
 * A player with kids mode turned on is a kid's player: it starts locked,
 * with its own settings and resume files. Locked means a short fixed main
 * menu, only the actions listed in kids_filter_action(), only the plugins
 * on the allow-list, music files only in the browser and charge-only USB.
 * Vol+ and play/pause held together ask for the PIN; the right PIN gives a
 * parent session (everything, as on any player) until power off.
 *
 * Everything here is an allow-list: what is not named is refused. Keep it
 * that way when adding to it.
 *
 * Files, all on the card:
 *   /.rockbox/kids/state.cfg        this player: on or off, PIN, bedtime
 *   /.rockbox/kids/plugins.txt      this player's allowed plugins
 *   /.rockbox/kids/default.cfg      golden settings (from git, tools/ts17/kids)
 *   /.rockbox/kids/plugins.default  golden plugin list (from git)
 *   /.rockbox/kids_config.cfg, /.rockbox/.kids_resume.cfg
 *                                   a kid's player's settings and resume
 */
#include "config.h"

#ifdef HAVE_KIDS_MODE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kids_mode.h"
#include "action.h"
#include "button.h"
#include "kernel.h"
#include "file.h"
#include "dir.h"
#include "lang.h"
#include "misc.h"
#include "menu.h"
#include "settings.h"
#include "splash.h"
#include "list.h"
#include "yesno.h"
#include "icon.h"
#include "root_menu.h"
#include "plugin.h"
#include "tree.h"
#include "rbpaths.h"
#include "timefuncs.h"
#include "usb.h"
#include "powermgmt.h"
#include "onplay.h"
#include "audio.h"
#include "metadata.h"
#include "string-extra.h"

#define KIDS_DIR             ROCKBOX_DIR "/kids"
#define KIDS_STATE           KIDS_DIR "/state.cfg"
#define KIDS_DEFAULTS        KIDS_DIR "/default.cfg"
#define KIDS_PLUGINS         KIDS_DIR "/plugins.txt"
#define KIDS_PLUGINS_DEFAULT KIDS_DIR "/plugins.default"
#define KIDS_CONFIGFILE      ROCKBOX_DIR "/kids_config.cfg"
#define KIDS_RESUMEFILE      ROCKBOX_DIR "/.kids_resume.cfg"

/* The PIN: four ring keys, kept as letters */
#define PIN_LEN         4
#define PIN_KEYS        "MBPNO"     /* M, Back, previous, next, play/pause */
#define PIN_TIMEOUT     (10 * HZ)   /* no key: the prompt closes */
#define PIN_MISSES      3           /* wrong PINs before a pause */
#define PIN_PAUSE       (60 * HZ)

/* Held together this long: the PIN prompt (a parent session: lock again).
 * Vol+ is the one key that combines with a ring key (button-ts17.c). */
#define GESTURE_KEYS    (BUTTON_VOL_UP | BUTTON_SELECT)
#define GESTURE_HOLD    (2 * HZ)

/* Bedtime when no file says otherwise, in minutes of the day; and what it
 * closes besides the plugins: everything under this folder (podcasts and
 * audiobooks, in their own folders, go on) */
#define BEDTIME_START   (19 * 60)
#define BEDTIME_END     (6 * 60 + 30)
#define BEDTIME_MUSIC   "/Music"

#define MAX_PLUGINS     24
#define PLUGIN_NAME_MAX 40          /* "games/sliding_puzzle" */

static bool enabled;            /* a kid's player, as read at start */
static bool parent_session;     /* PIN given; until power off */
static char pin[PIN_LEN + 1];
static bool bedtime_on;
static int bedtime_start, bedtime_end;      /* minutes of the day */
static char plugins[MAX_PLUGINS][PLUGIN_NAME_MAX];
static int plugin_count;
static bool menu_restart;
static int pin_misses;
static long pin_paused_until;

/** State and lists on the card **/

static bool pin_valid(const char *s)
{
    if (strlen(s) != PIN_LEN)
        return false;
    for (; *s; s++)
        if (!strchr(PIN_KEYS, *s))
            return false;
    return true;
}

static void parse_minutes(const char *value, int *minutes)
{
    int h = atoi(value);
    const char *colon = strchr(value, ':');
    int m = colon ? atoi(colon + 1) : 0;
    if (h >= 0 && h < 24 && m >= 0 && m < 60)
        *minutes = h * 60 + m;
}

/* default.cfg holds the golden bedtime beside Rockbox's own settings;
 * state.cfg holds this player's, and what only a player has */
static void read_cfg(const char *file, bool state, bool *on, bool *reset)
{
    char line[80];
    char *name, *value;
    int fd = open(file, O_RDONLY);
    if (fd < 0)
        return;
    while (read_line(fd, line, sizeof line) > 0) {
        if (!settings_parseline(line, &name, &value))
            continue;
        if (!strcasecmp(name, "kids bedtime"))
            bedtime_on = !strcasecmp(value, "on");
        else if (!strcasecmp(name, "kids bedtime start"))
            parse_minutes(value, &bedtime_start);
        else if (!strcasecmp(name, "kids bedtime end"))
            parse_minutes(value, &bedtime_end);
        else if (!state)
            continue;
        else if (!strcasecmp(name, "kids mode"))
            *on = !strcasecmp(value, "on");
        else if (!strcasecmp(name, "kids pin") && pin_valid(value))
            strcpy(pin, value);
        else if (!strcasecmp(name, "kids reset"))
            *reset = !strcasecmp(value, "yes");
    }
    close(fd);
}

static void write_state(bool on, bool reset)
{
    if (!dir_exists(KIDS_DIR))
        mkdir(KIDS_DIR);
    int fd = open(KIDS_STATE, O_CREAT | O_WRONLY | O_TRUNC, 0666);
    if (fd < 0)
        return;
    fdprintf(fd, "# Kids mode on this player (docs/ts17/kids-mode.md).\r\n"
                 "# Delete this file to turn kids mode off and forget the PIN.\r\n"
                 "# PIN letters: M, B = Back, P = previous, N = next,"
                 " O = play/pause.\r\n"
                 "kids mode: %s\r\n", on ? "on" : "off");
    if (pin[0])
        fdprintf(fd, "kids pin: %s\r\n", pin);
    if (reset)
        fdprintf(fd, "kids reset: yes\r\n");
    fdprintf(fd, "kids bedtime: %s\r\n"
                 "kids bedtime start: %02d:%02d\r\n"
                 "kids bedtime end: %02d:%02d\r\n",
             bedtime_on ? "on" : "off",
             bedtime_start / 60, bedtime_start % 60,
             bedtime_end / 60, bedtime_end % 60);
    close(fd);
}

/* One plugin a line, as its path under the plugin folder without ".rock"
 * ("games/2048"); # starts a comment */
static void read_plugins(void)
{
    char line[80];
    int fd = open(KIDS_PLUGINS, O_RDONLY);
    if (fd < 0)
        fd = open(KIDS_PLUGINS_DEFAULT, O_RDONLY);
    plugin_count = 0;
    if (fd < 0)
        return;
    while (plugin_count < MAX_PLUGINS && read_line(fd, line, sizeof line) > 0) {
        char *name = skip_whitespace(line);
        char *end = name + strlen(name);
        while (end > name && (end[-1] == ' ' || end[-1] == '\t'))
            *--end = '\0';
        if (end - name > 5 && !strcasecmp(end - 5, ".rock"))
            end[-5] = '\0';
        if (!*name || *name == '#' || strlen(name) >= PLUGIN_NAME_MAX)
            continue;
        strcpy(plugins[plugin_count++], name);
    }
    close(fd);
}

static void write_plugins(void)
{
    if (!dir_exists(KIDS_DIR))
        mkdir(KIDS_DIR);
    int fd = open(KIDS_PLUGINS, O_CREAT | O_WRONLY | O_TRUNC, 0666);
    if (fd < 0)
        return;
    fdprintf(fd, "# Plugins a kid may start on this player, one a line.\r\n");
    for (int i = 0; i < plugin_count; i++)
        fdprintf(fd, "%s\r\n", plugins[i]);
    close(fd);
}

/* "/.rockbox/rocks/games/2048.rock" as "games/2048"; false for a path
 * that is not a plugin under the plugin folder */
static bool plugin_key(const char *path, char *key, size_t size)
{
    size_t dir = strlen(PLUGIN_DIR);
    if (strncasecmp(path, PLUGIN_DIR, dir) || path[dir] != '/')
        return false;
    path += dir + 1;
    size_t len = strlen(path);
    if (len <= 5 || strcasecmp(path + len - 5, ".rock") || len - 5 >= size)
        return false;
    memcpy(key, path, len - 5);
    key[len - 5] = '\0';
    return true;
}

static int plugin_find(const char *key)
{
    for (int i = 0; i < plugin_count; i++)
        if (!strcasecmp(plugins[i], key))
            return i;
    return -1;
}

static const char *plugin_label(const char *key)
{
    const char *slash = strrchr(key, '/');
    return slash ? slash + 1 : key;
}

/** Lock state **/

bool kids_enabled(void)
{
    return enabled;
}

bool kids_locked(void)
{
    return enabled && !parent_session;
}

const char *kids_settings_file(enum kids_settings_file which)
{
    static const char * const files[2][KIDS_FILE_COUNT] = {
        {
            [KIDS_FILE_CONFIG]      = CONFIGFILE,
            [KIDS_FILE_CONFIG_OLD]  = CONFIGFILE ".old",
            [KIDS_FILE_RESUME]      = RESUMEFILE,
            [KIDS_FILE_RESUME_OLD]  = RESUMEFILE ".old",
#ifdef ROCKBOX_NO_TEMP_SETTINGS_FILE
            [KIDS_FILE_CONFIG_TEMP] = CONFIGFILE,
            [KIDS_FILE_RESUME_TEMP] = RESUMEFILE,
#else
            [KIDS_FILE_CONFIG_TEMP] = CONFIGFILE ".new",
            [KIDS_FILE_RESUME_TEMP] = RESUMEFILE ".new",
#endif
        },
        {
            [KIDS_FILE_CONFIG]      = KIDS_CONFIGFILE,
            [KIDS_FILE_CONFIG_OLD]  = KIDS_CONFIGFILE ".old",
            [KIDS_FILE_RESUME]      = KIDS_RESUMEFILE,
            [KIDS_FILE_RESUME_OLD]  = KIDS_RESUMEFILE ".old",
#ifdef ROCKBOX_NO_TEMP_SETTINGS_FILE
            [KIDS_FILE_CONFIG_TEMP] = KIDS_CONFIGFILE,
            [KIDS_FILE_RESUME_TEMP] = KIDS_RESUMEFILE,
#else
            [KIDS_FILE_CONFIG_TEMP] = KIDS_CONFIGFILE ".new",
            [KIDS_FILE_RESUME_TEMP] = KIDS_RESUMEFILE ".new",
#endif
        },
    };
    return files[enabled][which];
}

const char *kids_defaults_file(void)
{
    return KIDS_DEFAULTS;
}

/* The lock changed: the main menu, USB and every open menu follow */
static void apply_lock(void)
{
    root_menu_kids(kids_locked());
#ifdef HAVE_USB_POWER
    usb_charge_lock(kids_locked());
#endif
    menu_restart = true;
}

/* Not inside a plugin: its menus are its own, and one that reopens a
 * menu that ended would spin; the main menu is rebuilt when it is left */
bool kids_menu_restart(void)
{
    return menu_restart && get_current_activity() != ACTIVITY_PLUGIN;
}

void kids_menu_restarted(void)
{
    menu_restart = false;
}

void kids_init(void)
{
    bool on = false, reset = false;

    bedtime_on = true;
    bedtime_start = BEDTIME_START;
    bedtime_end = BEDTIME_END;
    read_cfg(KIDS_DEFAULTS, false, &on, &reset);
    read_cfg(KIDS_STATE, true, &on, &reset);
    enabled = on && pin[0];     /* no PIN, no way out: stay a normal player */

    if (reset) {
        /* asked for in the menu, done here, before anything is loaded:
         * the kid's settings, resume and plugin list go, so the golden
         * files apply (settings.c, read_plugins()) */
        static const char * const gone[] = {
            KIDS_CONFIGFILE, KIDS_CONFIGFILE ".new", KIDS_CONFIGFILE ".old",
            KIDS_RESUMEFILE, KIDS_RESUMEFILE ".new", KIDS_RESUMEFILE ".old",
            KIDS_PLUGINS,
        };
        for (unsigned i = 0; i < ARRAYLEN(gone); i++)
            remove(gone[i]);
        bedtime_on = true;
        bedtime_start = BEDTIME_START;
        bedtime_end = BEDTIME_END;
        read_cfg(KIDS_DEFAULTS, false, &on, &reset);
        write_state(on, false);
    }
    read_plugins();
    root_menu_kids(kids_locked());
#ifdef HAVE_USB_POWER
    usb_charge_lock(kids_locked());
#endif
}

/** Bedtime: plugins and the Music folder are closed; podcasts,
    audiobooks, radio and recording go on **/

static bool bedtime_now(void)
{
    if (!bedtime_on || bedtime_start == bedtime_end)
        return false;
    struct tm *tm = get_time();
    if (!valid_time(tm))
        return false;
    int now = tm->tm_hour * 60 + tm->tm_min;
    if (bedtime_start < bedtime_end)
        return now >= bedtime_start && now < bedtime_end;
    return now >= bedtime_start || now < bedtime_end;
}

static bool bedtime_music(const char *path)
{
    size_t len = strlen(BEDTIME_MUSIC);
    return !strncasecmp(path, BEDTIME_MUSIC, len) &&
           (path[len] == '/' || path[len] == '\0');
}

/* filetree.c: at bedtime a locked player does not list the Music folder */
bool kids_bedtime_hides(const char *dir, const char *name)
{
    char path[MAX_PATH];
    if (!kids_locked() || !bedtime_now())
        return false;
    snprintf(path, sizeof path, "%s/%s", dir[1] ? dir : "", name);
    return bedtime_music(path);
}

/* A track from the Music folder playing at bedtime stops: one started
 * before bedtime, a resumed one, one a playlist reached. Looked at once a
 * second, from the action filter (the main thread). */
static void bedtime_stop_music(void)
{
    static long next;
    if (TIME_BEFORE(current_tick, next))
        return;
    next = current_tick + HZ;
    if (!(audio_status() & AUDIO_STATUS_PLAY) || !bedtime_now())
        return;
    struct mp3entry *id3 = audio_current_track();
    if (id3 && bedtime_music(id3->path))
        audio_stop();
}

/** The PIN **/

/* Four ring keys into PIN (letters); false if left by on/off, a Vol key,
 * USB or no key for PIN_TIMEOUT. Reads the keys themselves: the PIN must
 * not depend on the keymap, nor pass through the action filter. */
static bool pin_ask(const char *title, char *entered)
{
    int n = 0;
    long end = current_tick + PIN_TIMEOUT;
    char shown[PIN_LEN + 1];

    while (button_status() && TIME_BEFORE(current_tick, end))
        sleep(HZ / 20);         /* the gesture's keys, let go */
    button_clear_queue();
    while (n < PIN_LEN) {
        for (int i = 0; i < PIN_LEN; i++)
            shown[i] = i < n ? '*' : '-';
        shown[PIN_LEN] = '\0';
        splashf(0, "%s\n%s", title, shown);
        int button = button_get_w_tmo(PIN_TIMEOUT);
        char key = 0;
        switch (button) {
        case BUTTON_UP:     key = 'M'; break;
        case BUTTON_DOWN:   key = 'B'; break;
        case BUTTON_LEFT:   key = 'P'; break;
        case BUTTON_RIGHT:  key = 'N'; break;
        case BUTTON_SELECT: key = 'O'; break;
        case BUTTON_NONE:
        case BUTTON_POWER:
        case BUTTON_VOL_UP:
        case BUTTON_VOL_DOWN:
            return false;
        default:
            if (default_event_handler(button) == SYS_USB_CONNECTED)
                return false;
            break;
        }
        if (key)
            entered[n++] = key;
    }
    entered[n] = '\0';
    splashf(0, "%s\n****", title);
    while (button_status() && TIME_BEFORE(current_tick, end))
        sleep(HZ / 20);
    button_clear_queue();
    return true;
}

/* A new PIN, entered twice */
static bool pin_set(void)
{
    char first[PIN_LEN + 1], second[PIN_LEN + 1];
    if (!pin_ask(str(LANG_KIDS_NEW_PIN), first) ||
        !pin_ask(str(LANG_KIDS_REPEAT_PIN), second))
        return false;
    if (strcmp(first, second)) {
        splash(HZ * 2, ID2P(LANG_KIDS_WRONG_PIN));
        return false;
    }
    strcpy(pin, first);
    return true;
}

static bool pin_check(void)
{
    char entered[PIN_LEN + 1];
    if (pin_misses >= PIN_MISSES) {
        if (TIME_BEFORE(current_tick, pin_paused_until))
            return false;       /* no prompt at all for a while */
        pin_misses = 0;
    }
    if (!pin_ask(str(LANG_KIDS_ENTER_PIN), entered))
        return false;
    if (!strcmp(entered, pin)) {
        pin_misses = 0;
        return true;
    }
    if (++pin_misses >= PIN_MISSES)
        pin_paused_until = current_tick + PIN_PAUSE;
    splash(HZ * 2, ID2P(LANG_KIDS_WRONG_PIN));
    return false;
}

/* Vol+ and play/pause, both held for GESTURE_HOLD */
static bool gesture(void)
{
    static long since;
    if ((button_status() & GESTURE_KEYS) != GESTURE_KEYS) {
        since = 0;
        return false;
    }
    if (!since) {
        since = current_tick | 1;
        return false;
    }
    if (TIME_BEFORE(current_tick, since + GESTURE_HOLD))
        return false;
    since = 0;
    return true;
}

/* The action that takes the screen in front back to the main menu; open
 * menus leave by themselves (kids_menu_restart()) */
static int leave_action(void)
{
    switch (get_current_activity()) {
    case ACTIVITY_WPS:
        return ACTION_WPS_MENU;
#if CONFIG_TUNER
    case ACTIVITY_FM:
        return ACTION_FM_EXIT;
#endif
    case ACTIVITY_RECORDING:
        return ACTION_STD_CANCEL;
    case ACTIVITY_FILEBROWSER:
    case ACTIVITY_DATABASEBROWSER:
    case ACTIVITY_PLAYLISTBROWSER:
    case ACTIVITY_PLAYLISTVIEWER:
        return ACTION_STD_MENU;
    default:
        return ACTION_REDRAW;
    }
}

static void lock_now(void)
{
    parent_session = false;
    apply_lock();
    splash(HZ, ID2P(LANG_KIDS_MODE));
}

/** The hooks **/

int kids_filter_action(int context, int action)
{
    (void)context;
    if (!enabled)
        return action;

    if (gesture()) {
        if (parent_session) {
            lock_now();
            return leave_action();
        }
        if (!pin_check())
            return ACTION_REDRAW;       /* the prompt drew over the screen */
        parent_session = true;
        apply_lock();
        splash(HZ * 2, ID2P(LANG_KIDS_PARENT_SESSION));
        return leave_action();
    }
    if (parent_session || IS_SYSEVENT(action))
        return action;
    bedtime_stop_music();

    /* A locked player's actions. Not here: context menus, the
     * quickscreen, hotkeys, track info, pitch, the playlist view,
     * bookmarks, A-B, the radio's menu and recording. */
    switch (action) {
    case ACTION_NONE:
    case ACTION_UNKNOWN:
    case ACTION_REDRAW:
    /* lists and menus */
    case ACTION_STD_PREV:
    case ACTION_STD_PREVREPEAT:
    case ACTION_STD_NEXT:
    case ACTION_STD_NEXTREPEAT:
    case ACTION_STD_OK:
    case ACTION_STD_CANCEL:
    case ACTION_LISTTREE_PGUP:
    case ACTION_LISTTREE_PGDOWN:
#ifdef HAVE_VOLUME_IN_LIST
    case ACTION_LIST_VOLUP:
    case ACTION_LIST_VOLDOWN:
#endif
    case ACTION_TREE_ROOT_INIT:
    case ACTION_TREE_PGLEFT:
    case ACTION_TREE_PGRIGHT:
    case ACTION_TREE_STOP:
    case ACTION_TREE_WPS:
    /* Now Playing; its menu is kids_onplay()'s */
    case ACTION_WPS_BROWSE:
    case ACTION_WPS_PLAY:
    case ACTION_WPS_SEEKBACK:
    case ACTION_WPS_SEEKFWD:
    case ACTION_WPS_STOPSEEK:
    case ACTION_WPS_SKIPNEXT:
    case ACTION_WPS_SKIPPREV:
    case ACTION_WPS_STOP:
    case ACTION_WPS_VOLDOWN:
    case ACTION_WPS_VOLUP:
    case ACTION_WPS_CONTEXT:
    case ACTION_WPS_MENU:
#ifdef HAVE_SCREEN_OFF_KEY
    case ACTION_WPS_SCREEN_OFF:
#endif
    /* the radio: tune, presets, mute, leave */
    case ACTION_FM_PRESET:
    case ACTION_FM_STOP:
    case ACTION_FM_MODE:
    case ACTION_FM_EXIT:
    case ACTION_FM_PLAY:
    case ACTION_FM_NEXT_PRESET:
    case ACTION_FM_PREV_PRESET:
    /* recording: start, pause, new file */
    case ACTION_REC_PAUSE:
    case ACTION_REC_NEWFILE:
    /* a value (the volume on the radio; shuffle and repeat) */
    case ACTION_SETTINGS_INC:
    case ACTION_SETTINGS_INCREPEAT:
    case ACTION_SETTINGS_DEC:
    case ACTION_SETTINGS_DECREPEAT:
    case ACTION_YESNO_ACCEPT:
    /* the keyboard: nothing in the kids' menus opens it, but an allowed
     * plugin may, and a keyboard with no keys could not be left */
    case ACTION_KBD_LEFT:
    case ACTION_KBD_RIGHT:
    case ACTION_KBD_CURSOR_LEFT:
    case ACTION_KBD_CURSOR_RIGHT:
    case ACTION_KBD_SELECT:
    case ACTION_KBD_PAGE_FLIP:
    case ACTION_KBD_DONE:
    case ACTION_KBD_ABORT:
    case ACTION_KBD_BACKSPACE:
    case ACTION_KBD_UP:
    case ACTION_KBD_DOWN:
        return action;
    case ACTION_STD_MENU: {
        /* the main menu from a list; on the radio and the recording
         * screen it is their settings (and the presets list's "add") */
        enum current_activity activity = get_current_activity();
        if (activity == ACTIVITY_FM || activity == ACTIVITY_RECORDING)
            return ACTION_NONE;
        return action;
    }
    default:
        return ACTION_NONE;
    }
}

bool kids_plugin_allowed(const char *path)
{
    char key[PLUGIN_NAME_MAX];
    if (!kids_locked())
        return true;
    return !bedtime_now() && plugin_key(path, key, sizeof key) &&
           plugin_find(key) >= 0;
}

bool kids_screen_allowed(int screen)
{
    if (!kids_locked())
        return true;
    if (screen == GO_TO_ROOTITEM_CONTEXT)
        return false;   /* a main menu item's settings */
    if (screen <= GO_TO_ROOT)
        return true;    /* root, previous, USB: each leads here again */
    switch (screen) {
    case GO_TO_FILEBROWSER:
    case GO_TO_WPS:
#ifdef HAVE_RECORDING
    case GO_TO_RECSCREEN:
#endif
#if CONFIG_TUNER
    case GO_TO_FM:
#endif
    case GO_TO_BROWSEPLUGINS:   /* kids_plugins_screen() */
    case GO_TO_PLUGIN:          /* plugin.c asks kids_plugin_allowed() */
        return true;
    default:
        return false;
    }
}

static const char *plugins_name(int item, void *data, char *buf, size_t len)
{
    (void)data;
    (void)buf;
    (void)len;
    return plugin_label(plugins[item]);
}

static enum themable_icons plugins_icon(int item, void *data)
{
    (void)item;
    (void)data;
    return Icon_Plugin;
}

static bool plugins_list(const char *title, int *selection)
{
    struct simplelist_info info;
    simplelist_info_init(&info, (char *)title, plugin_count, NULL);
    info.get_name = plugins_name;
    info.get_icon = plugins_icon;
    info.selection = *selection >= 0 && *selection < plugin_count ?
                     *selection : 0;
    if (simplelist_show_list(&info))
        return false;           /* USB */
    *selection = info.selection;
    return info.selection >= 0;
}

/* One flat list in place of Games, Applications and Demos */
int kids_plugins_screen(void)
{
    static int selection;
    char path[MAX_PATH];

    for (;;) {
        if (bedtime_now()) {
            splash(HZ * 2, ID2P(LANG_KIDS_PLUGINS_CLOSED));
            return GO_TO_PREVIOUS;
        }
        if (!plugin_count) {
            splash(HZ, ID2P(LANG_KIDS_NO_PLUGINS));
            return GO_TO_PREVIOUS;
        }
        if (!plugins_list(str(LANG_PLUGINS), &selection)) {
            if (selection == -2)        /* on/off: Now Playing */
                return GO_TO_PREVIOUS_MUSIC;
            selection = 0;
            return GO_TO_PREVIOUS;
        }
        snprintf(path, sizeof path, PLUGIN_DIR "/%s.rock", plugins[selection]);
        switch (plugin_load(path, NULL)) {
        case PLUGIN_GOTO_WPS:
            return GO_TO_WPS;
        case PLUGIN_GOTO_ROOT:
        case PLUGIN_USB_CONNECTED:
            return GO_TO_ROOT;
        default:
            break;
        }
    }
}

/* Now Playing's menu on a locked player */
MENUITEM_SETTING(kids_shuffle, &global_settings.playlist_shuffle, NULL);
MENUITEM_SETTING(kids_repeat, &global_settings.repeat_mode, NULL);
MAKE_MENU(kids_wps_menu, ID2P(LANG_PLAYBACK), NULL, Icon_Playback_menu,
          &kids_shuffle, &kids_repeat);

int kids_onplay(int from_context)
{
    if (from_context == CONTEXT_WPS)
        do_menu(&kids_wps_menu, NULL, NULL, false);
    return ONPLAY_OK;
}

/** Settings > Kids Mode (a normal player, or a parent session) **/

static void restart(void)
{
    splash(HZ, ID2P(LANG_KIDS_RESTARTING));
    sys_reboot();       /* saves this start's settings to this start's files */
}

/* Kids mode on or off is read at start (the settings files in use depend
 * on it), so turning it either way restarts the player */
static int turn_on_off(void)
{
    if (enabled) {
        if (!yesno_pop(ID2P(LANG_KIDS_TURN_OFF)))
            return 0;
    } else if (!pin[0] && !pin_set())
        return 0;
    write_state(!enabled, false);
    restart();
    return 0;
}

static char *turn_on_off_text(int sel, void *data, char *buf, size_t len)
{
    (void)sel;
    (void)data;
    (void)buf;
    (void)len;
    return (char *)str(enabled ? LANG_KIDS_TURN_OFF : LANG_KIDS_TURN_ON);
}

static int lock_item(void)
{
    lock_now();
    return 0;
}

static int needs_session(int action, const struct menu_item_ex *item,
                         struct gui_synclist *list)
{
    (void)item;
    (void)list;
    if (action == ACTION_REQUEST_MENUITEM && !enabled)
        return ACTION_EXIT_MENUITEM;
    return action;
}

static int change_pin(void)
{
    if (pin_set()) {
        write_state(enabled, false);
        splash(HZ, ID2P(LANG_KIDS_PIN_SET));
    }
    return 0;
}

/* The allowed plugins; play/pause on one takes it off the list */
static int allowed_plugins(void)
{
    int selection = 0;
    for (;;) {
        if (!plugin_count) {
            splash(HZ, ID2P(LANG_KIDS_NO_PLUGINS));
            return 0;
        }
        if (!plugins_list(str(LANG_KIDS_PLUGINS_ALLOWED), &selection))
            return 0;
        splashf(HZ, str(LANG_KIDS_PLUGIN_REMOVED),
                plugin_label(plugins[selection]));
        memmove(plugins[selection], plugins[selection + 1],
                (plugin_count - selection - 1) * PLUGIN_NAME_MAX);
        plugin_count--;
        write_plugins();
    }
}

/* Browse the plugin folders; choosing a plugin adds it, or takes it off */
static int pick_plugin(void)
{
    char path[MAX_PATH];
    char key[PLUGIN_NAME_MAX];
    struct browse_context browse = {
        .dirfilter = SHOW_PLUGINS,
        .title = str(LANG_KIDS_PLUGIN_PICK),
        .icon = Icon_Plugin,
        .root = PLUGIN_DIR,
        .buf = path,
        .bufsize = sizeof path,
    };

    for (;;) {
        browse.flags = BROWSE_SELECTONLY | BROWSE_NO_CONTEXT_MENU;
        path[0] = '\0';
        rockbox_browse(&browse);
        if (!(browse.flags & BROWSE_SELECTED) ||
            !plugin_key(path, key, sizeof key))
            return 0;
        int at = plugin_find(key);
        if (at >= 0) {
            memmove(plugins[at], plugins[at + 1],
                    (plugin_count - at - 1) * PLUGIN_NAME_MAX);
            plugin_count--;
            splashf(HZ, str(LANG_KIDS_PLUGIN_REMOVED), plugin_label(key));
        } else if (plugin_count < MAX_PLUGINS) {
            strcpy(plugins[plugin_count++], key);
            splashf(HZ, str(LANG_KIDS_PLUGIN_ADDED), plugin_label(key));
        } else {
            splash(HZ, ID2P(LANG_KIDS_LIST_FULL));
            continue;
        }
        write_plugins();
    }
}

static int bedtime_toggle(void)
{
    bool was = bedtime_on;
    set_bool(str(LANG_KIDS_BEDTIME), &bedtime_on);
    if (bedtime_on != was)
        write_state(enabled, false);
    return 0;
}

static const char *minutes_text(char *buf, size_t len, int value,
                                const char *unit)
{
    (void)unit;
    snprintf(buf, len, "%02d:%02d", value / 60, value % 60);
    return buf;
}

static int bedtime_time(void *param)
{
    int *minutes = param;
    int was = *minutes;
    set_int(str(minutes == &bedtime_start ? LANG_KIDS_BEDTIME_START :
                                            LANG_KIDS_BEDTIME_END),
            "", UNIT_INT, minutes, NULL, 15, 0, 24 * 60 - 15, minutes_text);
    if (*minutes != was)
        write_state(enabled, false);
    return 0;
}

/* Back to the golden files: asked for here, done at the next start
 * (kids_init()), which this restart is */
static int reset_defaults(void)
{
    if (!yesno_pop(ID2P(LANG_KIDS_RESET)))
        return 0;
    write_state(enabled, true);
    restart();
    return 0;
}

MENUITEM_FUNCTION_DYNTEXT(kids_turn_item, 0, turn_on_off, turn_on_off_text,
                          NULL, NULL, NULL, Icon_NOICON);
MENUITEM_FUNCTION(kids_lock_item, 0, ID2P(LANG_KIDS_LOCK_NOW), lock_item,
                  needs_session, Icon_NOICON);
MENUITEM_FUNCTION(kids_pin_item, 0, ID2P(LANG_KIDS_CHANGE_PIN), change_pin,
                  NULL, Icon_NOICON);
MENUITEM_FUNCTION(kids_allowed_item, 0, ID2P(LANG_KIDS_PLUGINS_ALLOWED),
                  allowed_plugins, NULL, Icon_NOICON);
MENUITEM_FUNCTION(kids_pick_item, 0, ID2P(LANG_KIDS_PLUGIN_PICK),
                  pick_plugin, NULL, Icon_NOICON);
MENUITEM_FUNCTION(kids_bedtime_item, 0, ID2P(LANG_KIDS_BEDTIME),
                  bedtime_toggle, NULL, Icon_NOICON);
MENUITEM_FUNCTION_W_PARAM(kids_bedtime_start_item, 0,
                          ID2P(LANG_KIDS_BEDTIME_START), bedtime_time,
                          &bedtime_start, NULL, Icon_NOICON);
MENUITEM_FUNCTION_W_PARAM(kids_bedtime_end_item, 0,
                          ID2P(LANG_KIDS_BEDTIME_END), bedtime_time,
                          &bedtime_end, NULL, Icon_NOICON);
MENUITEM_FUNCTION(kids_reset_item, 0, ID2P(LANG_KIDS_RESET), reset_defaults,
                  NULL, Icon_NOICON);

MAKE_MENU(kids_menu, ID2P(LANG_KIDS_MODE), NULL, Icon_NOICON,
          &kids_turn_item, &kids_lock_item, &kids_pin_item,
          &kids_allowed_item, &kids_pick_item,
          &kids_bedtime_item, &kids_bedtime_start_item, &kids_bedtime_end_item,
          &kids_reset_item);

#endif /* HAVE_KIDS_MODE */
