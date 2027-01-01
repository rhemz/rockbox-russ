/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Kids mode: a player locked down to a short main menu, a few plugins and
 * no settings, until a parent enters the PIN. What it allows and why:
 * docs/ts17/kids-mode.md. The rule for every hook: a locked player allows
 * only what is listed in kids_mode.c; anything new stays out until it is
 * added there.
 */
#ifndef KIDS_MODE_H
#define KIDS_MODE_H

#include <stdbool.h>
#include "config.h"

#ifdef HAVE_KIDS_MODE
#include "menu.h"

/* settings.c: a kid's player has its own settings and resume files */
enum kids_settings_file {
    KIDS_FILE_CONFIG,
    KIDS_FILE_CONFIG_TEMP,
    KIDS_FILE_CONFIG_OLD,
    KIDS_FILE_RESUME,
    KIDS_FILE_RESUME_TEMP,
    KIDS_FILE_RESUME_OLD,
    KIDS_FILE_COUNT
};
const char *kids_settings_file(enum kids_settings_file which);
/* The golden defaults, loaded while a kid's player has no settings file */
const char *kids_defaults_file(void);

/* main.c, before settings_load(): reads the state file */
void kids_init(void);

/* This is a kid's player (kids mode is turned on) */
bool kids_enabled(void);
/* A kid's player with no parent session: everything below applies */
bool kids_locked(void);

/* action.c: the action a locked player may have (else ACTION_NONE); also
 * watches for the PIN gesture */
int kids_filter_action(int context, int action);
/* plugin.c: may this plugin load on a locked player now? */
bool kids_plugin_allowed(const char *path);
/* root_menu.c: may a locked player open this GO_TO_ screen? */
bool kids_screen_allowed(int screen);
/* filetree.c: at bedtime a locked player does not list the Music folder */
bool kids_bedtime_hides(const char *dir, const char *name);
/* root_menu.c: the locked player's Plugins screen */
int kids_plugins_screen(void);
/* onplay.c: the locked player's context menu (Now Playing: shuffle and
 * repeat; nothing elsewhere) */
int kids_onplay(int from_context);

/* menu.c: locking or unlocking ends every open menu, so the main menu is
 * built again; root_menu.c clears it when the main menu opens */
bool kids_menu_restart(void);
void kids_menu_restarted(void);

/* root_menu.c: puts the kids' main menu in place, or the parent's back */
void root_menu_kids(bool locked);

/* Settings > Kids Mode */
extern const struct menu_item_ex kids_menu;

#else /* !HAVE_KIDS_MODE */
#define kids_enabled() false
#define kids_locked()  false
#endif

#endif /* KIDS_MODE_H */
