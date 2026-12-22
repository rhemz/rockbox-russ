/* SPDX-License-Identifier: GPL-2.0-or-later */
/* TS17 keys (tengsen/ts17/button-target.h): the ring M (BUTTON_UP), Back
 * (BUTTON_DOWN), previous (LEFT), next (RIGHT), play/pause (SELECT); Vol+,
 * Vol-, on/off (BUTTON_POWER). The ring and Vol- share one resistor ladder,
 * so no two of them can be held together; only Vol+ and on/off combine
 * with others. Held 2 s, on/off powers off, so it is used tapped only.
 *
 * The ring works as the YP3's five keys did (the owner's choice): M up,
 * Back down, previous back, next and play/pause in, hold play/pause the
 * screen's menu. The other three keys add: Vol+/Vol- the volume on Now
 * Playing, the radio and in lists, the text cursor in the keyboard; on/off
 * tapped Now Playing from a list, the screen off on Now Playing, back
 * elsewhere (on a dark screen it only lights it). Holds take the place of
 * the YP3's Up+Left: hold previous is the main menu (lists) or back (where
 * previous changes a value), hold next the quickscreen (lists). Now
 * Playing: M tapped the main menu, held the playlist; Back tapped the
 * files, held stop. On a dark screen with a track loaded, previous,
 * play/pause and next are media keys anywhere but Now Playing
 * (HAVE_DARK_MEDIA_KEYS, config/ts17.h). */
#include "config.h"
#include "action.h"
#include "button.h"

static const struct button_mapping standard[] = {
    { ACTION_STD_PREV, BUTTON_UP, BUTTON_NONE },
    { ACTION_STD_PREVREPEAT, BUTTON_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_STD_NEXT, BUTTON_DOWN, BUTTON_NONE },
    { ACTION_STD_NEXTREPEAT, BUTTON_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_STD_OK, BUTTON_SELECT|BUTTON_REL, BUTTON_SELECT },
    { ACTION_STD_CONTEXT, BUTTON_SELECT|BUTTON_REPEAT, BUTTON_SELECT },
    { ACTION_STD_OK, BUTTON_RIGHT|BUTTON_REL, BUTTON_RIGHT },
    { ACTION_STD_CANCEL, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_STD_CANCEL, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
    LAST_ITEM_IN_LIST
};

/* Browser, lists and menus */
static const struct button_mapping lists[] = {
    /* once per hold (the first repeat only): the main menu takes the same
     * action as "back to where you were", so every repeat flipped between
     * the two while previous was held */
    { ACTION_STD_MENU, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_LEFT },
#ifdef HAVE_QUICKSCREEN
    { ACTION_STD_QUICKSCREEN, BUTTON_RIGHT|BUTTON_REPEAT, BUTTON_RIGHT },
#endif
    { ACTION_TREE_WPS, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
#ifdef HAVE_VOLUME_IN_LIST
    { ACTION_LIST_VOLUP, BUTTON_VOL_UP, BUTTON_NONE },
    { ACTION_LIST_VOLUP, BUTTON_VOL_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_LIST_VOLDOWN, BUTTON_VOL_DOWN, BUTTON_NONE },
    { ACTION_LIST_VOLDOWN, BUTTON_VOL_DOWN|BUTTON_REPEAT, BUTTON_NONE },
#endif
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_STD)
};

/* Now Playing: M and Back act on release so their holds can differ */
static const struct button_mapping wps[] = {
    { ACTION_WPS_PLAY, BUTTON_SELECT|BUTTON_REL, BUTTON_SELECT },
    { ACTION_WPS_CONTEXT, BUTTON_SELECT|BUTTON_REPEAT, BUTTON_SELECT },
    { ACTION_WPS_SKIPPREV, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_WPS_SKIPNEXT, BUTTON_RIGHT|BUTTON_REL, BUTTON_RIGHT },
    { ACTION_WPS_SEEKBACK, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_WPS_SEEKFWD, BUTTON_RIGHT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_WPS_STOPSEEK, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT|BUTTON_REPEAT },
    { ACTION_WPS_STOPSEEK, BUTTON_RIGHT|BUTTON_REL,
                           BUTTON_RIGHT|BUTTON_REPEAT },
    { ACTION_WPS_MENU, BUTTON_UP|BUTTON_REL, BUTTON_UP },
    { ACTION_WPS_VIEW_PLAYLIST, BUTTON_UP|BUTTON_REPEAT, BUTTON_UP },
    { ACTION_WPS_BROWSE, BUTTON_DOWN|BUTTON_REL, BUTTON_DOWN },
    { ACTION_WPS_STOP, BUTTON_DOWN|BUTTON_REPEAT, BUTTON_DOWN },
    { ACTION_WPS_VOLUP, BUTTON_VOL_UP, BUTTON_NONE },
    { ACTION_WPS_VOLUP, BUTTON_VOL_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_WPS_VOLDOWN, BUTTON_VOL_DOWN, BUTTON_NONE },
    { ACTION_WPS_VOLDOWN, BUTTON_VOL_DOWN|BUTTON_REPEAT, BUTTON_NONE },
#if defined(HAVE_SCREEN_OFF_KEY)
    /* the screen out (the owner's choice, 2026-12-18); a dark screen's
     * on/off only lights it (button.c) */
    { ACTION_WPS_SCREEN_OFF, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
#elif defined(HAVE_QUICKSCREEN)
    { ACTION_WPS_QUICKSCREEN, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
#else
    { ACTION_WPS_ID3SCREEN, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
#endif
    LAST_ITEM_IN_LIST
};

#ifdef HAVE_QUICKSCREEN
/* The ring picks the item on its side, one step per press (holding next
 * opened it from a list: the hold must not keep stepping); play/pause or
 * on/off closes it */
static const struct button_mapping quickscreen[] = {
    { ACTION_QS_TOP, BUTTON_UP, BUTTON_NONE },
    { ACTION_QS_DOWN, BUTTON_DOWN, BUTTON_NONE },
    { ACTION_QS_LEFT, BUTTON_LEFT, BUTTON_NONE },
    { ACTION_QS_RIGHT, BUTTON_RIGHT, BUTTON_NONE },
    { ACTION_QS_VOLUP, BUTTON_VOL_UP, BUTTON_NONE },
    { ACTION_QS_VOLUP, BUTTON_VOL_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_QS_VOLDOWN, BUTTON_VOL_DOWN, BUTTON_NONE },
    { ACTION_QS_VOLDOWN, BUTTON_VOL_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_STD_CANCEL, BUTTON_SELECT|BUTTON_REL, BUTTON_NONE },
    { ACTION_STD_CANCEL, BUTTON_POWER|BUTTON_REL, BUTTON_NONE },
    LAST_ITEM_IN_LIST
};
#endif

/* Option values: M/Back change it */
static const struct button_mapping settings[] = {
    { ACTION_SETTINGS_INC, BUTTON_UP, BUTTON_NONE },
    { ACTION_SETTINGS_INCREPEAT, BUTTON_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_SETTINGS_DEC, BUTTON_DOWN, BUTTON_NONE },
    { ACTION_SETTINGS_DECREPEAT, BUTTON_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_STD)
};

/* Colour chooser, equaliser, record trigger: previous/next change the
 * value (hold previous is back), M/Back choose the field */
static const struct button_mapping values[] = {
    { ACTION_SETTINGS_INC, BUTTON_RIGHT, BUTTON_NONE },
    { ACTION_SETTINGS_INCREPEAT, BUTTON_RIGHT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_SETTINGS_DEC, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_STD_CANCEL, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_LEFT },
    { ACTION_NONE, BUTTON_LEFT, BUTTON_NONE },
    { ACTION_NONE, BUTTON_RIGHT|BUTTON_REL, BUTTON_NONE },
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_STD)
};

/* Set time/date: previous/next move between the fields, M/Back change the
 * number; hold previous or on/off leaves */
static const struct button_mapping settime[] = {
    { ACTION_SETTINGS_INC, BUTTON_UP, BUTTON_NONE },
    { ACTION_SETTINGS_INCREPEAT, BUTTON_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_SETTINGS_DEC, BUTTON_DOWN, BUTTON_NONE },
    { ACTION_SETTINGS_DECREPEAT, BUTTON_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_STD_NEXT, BUTTON_RIGHT, BUTTON_NONE },
    { ACTION_NONE, BUTTON_RIGHT|BUTTON_REL, BUTTON_NONE },
    { ACTION_STD_PREV, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_STD_CANCEL, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_LEFT },
    { ACTION_NONE, BUTTON_LEFT, BUTTON_NONE },
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_STD)
};

#if CONFIG_TUNER
/* FM radio, laid out as Now Playing: previous/next tune (held: seek),
 * play/pause mutes (held: the radio menu), M the presets (held: scan or
 * preset mode), Back leaves with the radio on (held: radio off), Vol+/Vol-
 * the volume, on/off leaves */
static const struct button_mapping fm[] = {
    { ACTION_FM_PLAY, BUTTON_SELECT|BUTTON_REL, BUTTON_SELECT },
    { ACTION_FM_MENU, BUTTON_SELECT|BUTTON_REPEAT, BUTTON_SELECT },
    { ACTION_STD_PREV, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_STD_NEXT, BUTTON_RIGHT|BUTTON_REL, BUTTON_RIGHT },
    { ACTION_STD_PREVREPEAT, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_STD_NEXTREPEAT, BUTTON_RIGHT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_FM_PRESET, BUTTON_UP|BUTTON_REL, BUTTON_UP },
    { ACTION_FM_MODE, BUTTON_UP|BUTTON_REPEAT, BUTTON_UP },
    { ACTION_FM_EXIT, BUTTON_DOWN|BUTTON_REL, BUTTON_DOWN },
    { ACTION_FM_STOP, BUTTON_DOWN|BUTTON_REPEAT, BUTTON_DOWN },
    { ACTION_SETTINGS_INC, BUTTON_VOL_UP, BUTTON_NONE },
    { ACTION_SETTINGS_INCREPEAT, BUTTON_VOL_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_SETTINGS_DEC, BUTTON_VOL_DOWN, BUTTON_NONE },
    { ACTION_SETTINGS_DECREPEAT, BUTTON_VOL_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_FM_EXIT, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
    LAST_ITEM_IN_LIST
};
#endif

#ifdef HAVE_RECORDING
/* Recording: play/pause starts or pauses (held: the menu), previous/next
 * change the selected value (hold previous leaves), M/Back choose it, hold
 * M a new file, on/off leaves */
static const struct button_mapping recscreen[] = {
    { ACTION_REC_PAUSE, BUTTON_SELECT|BUTTON_REL, BUTTON_SELECT },
    { ACTION_STD_MENU, BUTTON_SELECT|BUTTON_REPEAT, BUTTON_SELECT },
    { ACTION_STD_PREV, BUTTON_UP|BUTTON_REL, BUTTON_UP },
    { ACTION_REC_NEWFILE, BUTTON_UP|BUTTON_REPEAT, BUTTON_UP },
    { ACTION_NONE, BUTTON_UP, BUTTON_NONE },
    { ACTION_SETTINGS_INC, BUTTON_RIGHT, BUTTON_NONE },
    { ACTION_SETTINGS_INCREPEAT, BUTTON_RIGHT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_SETTINGS_DEC, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_STD_CANCEL, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_LEFT },
    { ACTION_NONE, BUTTON_LEFT, BUTTON_NONE },
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_STD)
};
#endif

/* Keyboard: the ring moves, play/pause types (held: done), hold next
 * deletes, hold M shows more characters, hold previous or on/off cancels,
 * Vol+ moves the text cursor back, Vol- forward (the owner's choice) */
static const struct button_mapping keyboard[] = {
    { ACTION_KBD_UP, BUTTON_UP|BUTTON_REL, BUTTON_UP },
    { ACTION_KBD_PAGE_FLIP, BUTTON_UP|BUTTON_REPEAT, BUTTON_UP },
    { ACTION_KBD_DOWN, BUTTON_DOWN, BUTTON_NONE },
    { ACTION_KBD_DOWN, BUTTON_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_KBD_LEFT, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_KBD_ABORT, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_LEFT },
    { ACTION_KBD_RIGHT, BUTTON_RIGHT|BUTTON_REL, BUTTON_RIGHT },
    { ACTION_KBD_BACKSPACE, BUTTON_RIGHT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_KBD_SELECT, BUTTON_SELECT|BUTTON_REL, BUTTON_SELECT },
    { ACTION_KBD_DONE, BUTTON_SELECT|BUTTON_REPEAT, BUTTON_SELECT },
    { ACTION_KBD_CURSOR_LEFT, BUTTON_VOL_UP, BUTTON_NONE },
    { ACTION_KBD_CURSOR_LEFT, BUTTON_VOL_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_KBD_CURSOR_RIGHT, BUTTON_VOL_DOWN, BUTTON_NONE },
    { ACTION_KBD_CURSOR_RIGHT, BUTTON_VOL_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_KBD_ABORT, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
    LAST_ITEM_IN_LIST
};

/* Yes/no: play/pause is yes, any other key no */
static const struct button_mapping yesno[] = {
    { ACTION_YESNO_ACCEPT, BUTTON_SELECT, BUTTON_NONE },
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_STD)
};

#ifdef HAVE_PITCHCONTROL
/* Pitch: tapped previous leaves, held it slows a timestretch */
static const struct button_mapping pitchscreen[] = {
    { ACTION_PS_INC_SMALL, BUTTON_UP, BUTTON_NONE },
    { ACTION_PS_INC_BIG, BUTTON_UP|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_PS_DEC_SMALL, BUTTON_DOWN, BUTTON_NONE },
    { ACTION_PS_DEC_BIG, BUTTON_DOWN|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_PS_NUDGE_RIGHT, BUTTON_RIGHT, BUTTON_NONE },
    { ACTION_PS_NUDGE_RIGHTOFF, BUTTON_RIGHT|BUTTON_REL, BUTTON_NONE },
    { ACTION_PS_FASTER, BUTTON_RIGHT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_PS_EXIT, BUTTON_LEFT|BUTTON_REL, BUTTON_LEFT },
    { ACTION_PS_SLOWER, BUTTON_LEFT|BUTTON_REPEAT, BUTTON_NONE },
    { ACTION_PS_TOGGLE_MODE, BUTTON_SELECT|BUTTON_REL, BUTTON_SELECT },
    { ACTION_PS_RESET, BUTTON_SELECT|BUTTON_REPEAT, BUTTON_SELECT },
    { ACTION_PS_EXIT, BUTTON_POWER|BUTTON_REL, BUTTON_POWER },
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_STD)
};
#endif

const struct button_mapping *get_context_mapping(int context)
{
    switch (context & ~CONTEXT_LOCKED) {
    case CONTEXT_WPS: return wps;
    case CONTEXT_SETTINGS: return settings;
    case CONTEXT_YESNOSCREEN: return yesno;
    case CONTEXT_TREE:
    case CONTEXT_LIST:
    case CONTEXT_MAINMENU: return lists;
    case CONTEXT_KEYBOARD: return keyboard;
    case CONTEXT_SETTINGS_TIME: return settime;
#ifdef HAVE_QUICKSCREEN
    case CONTEXT_QUICKSCREEN: return quickscreen;
#endif
#ifdef HAVE_PITCHCONTROL
    case CONTEXT_PITCHSCREEN: return pitchscreen;
#endif
#if CONFIG_TUNER
    case CONTEXT_FM: return fm;
#endif
#ifdef HAVE_RECORDING
    case CONTEXT_RECSCREEN: return recscreen;
#endif
    case CONTEXT_SETTINGS_EQ:
    case CONTEXT_SETTINGS_COLOURCHOOSER:
    case CONTEXT_SETTINGS_RECTRIGGER: return values;
    default: return standard;
    }
}

#ifdef HAVE_KEY_TEXT
/* For the first-boot welcome and plugins' start screens; welcome lines of
 * 34 characters at most */
const char *key_text(enum key_text what)
{
    switch (what) {
    case KEY_TEXT_HOME:
        return "previous (held)";
    case KEY_TEXT_WELCOME:
        return "Main menu: hold previous,\n"
               "or tap M in Now Playing.\n"
               "Tap on/off for Now Playing.";
    case KEY_TEXT_MENU:     /* plugins' Select + Up is pressed as it is */
        break;
    }
    return "";
}
#endif
