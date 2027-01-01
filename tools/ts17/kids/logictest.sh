#!/bin/bash
# logictest.sh : kids mode's own arithmetic, run on the PC.
# Takes the functions that need no player (the PIN's form, the bedtime
# window, what counts as Music, a plugin's name on the list) out of
# apps/kids_mode.c as they are, compiles them with a small harness and
# checks them. check.sh runs it. Needs a host C compiler (MSYS2's gcc;
# HOSTCC names another); without one it says so and passes.
R=$(cd "$(dirname "$0")/../../.." && pwd)
SRC=$R/apps/kids_mode.c
CC=${HOSTCC:-gcc}
if ! command -v "$CC" >/dev/null 2>&1; then
    echo "logic test: no host compiler ($CC), skipped"; exit 0
fi
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT

fn() {      # fn NAME : the function's text, from its first line to its "}"
    tr -d '\r' < "$SRC" | awk -v n="$1" '
        $0 ~ "^(static )?[a-z ]+[ *]" n "\\(" { on = 1 }
        on { print }
        on && /^}/ { found = 1; exit }
        END { if (!found) exit 1 }' ||
        { echo "logic test: $1() not found in apps/kids_mode.c" >&2; return 1; }
}
{
    cat <<'C'
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#define PLUGIN_DIR "/.rockbox/rocks"
static struct tm fake_tm;
static bool fake_valid = true;
static struct tm *get_time(void) { return &fake_tm; }
static bool valid_time(const struct tm *tm) { (void)tm; return fake_valid; }
C
    tr -d '\r' < "$SRC" |
        grep '^#define \(PIN_LEN\|PIN_KEYS\|BEDTIME_[A-Z]*\|MAX_PLUGINS\|PLUGIN_NAME_MAX\) ' || exit 1
    cat <<'C'
static bool bedtime_on;
static int bedtime_start, bedtime_end;
static char plugins[MAX_PLUGINS][PLUGIN_NAME_MAX];
static int plugin_count;
C
    for f in pin_valid parse_minutes plugin_key plugin_find bedtime_now \
             bedtime_music; do
        fn $f || exit 1
    done
    cat <<'C'
static int failed, checks;
#define CHECK(x) do { checks++; if (!(x)) { failed++; \
    printf("FAILED   line %d: %s\n", __LINE__, #x); } } while (0)
static bool at(int h, int m)
{
    fake_tm.tm_hour = h; fake_tm.tm_min = m;
    return bedtime_now();
}
static int minutes(const char *s)
{
    int v = -1;
    parse_minutes(s, &v);
    return v;
}
static bool key(const char *path, const char *want)
{
    char k[PLUGIN_NAME_MAX];
    if (!plugin_key(path, k, sizeof k))
        return want == NULL;
    return want && !strcmp(k, want);
}
int main(void)
{
    /* the PIN: four of the five ring keys' letters, capitals */
    CHECK(pin_valid("MBPN"));  CHECK(pin_valid("OOOO"));
    CHECK(!pin_valid("MBP"));  CHECK(!pin_valid("MBPNO"));
    CHECK(!pin_valid("MBPX")); CHECK(!pin_valid("mbpn"));
    CHECK(!pin_valid(""));

    /* times of day; a bad one leaves the value alone */
    CHECK(minutes("19:00") == 19 * 60);
    CHECK(minutes("06:30") == 6 * 60 + 30);
    CHECK(minutes("7") == 7 * 60);
    CHECK(minutes("23:59") == 23 * 60 + 59);
    CHECK(minutes("24:00") == -1);
    CHECK(minutes("12:60") == -1);
    CHECK(minutes("-1:00") == -1);

    /* the code's own bedtime: the golden file must say the same
     * (check.sh compares them) and it runs over midnight */
    bedtime_on = true;
    bedtime_start = BEDTIME_START; bedtime_end = BEDTIME_END;
    CHECK(bedtime_start == 19 * 60 && bedtime_end == 6 * 60 + 30);
    CHECK(!at(18, 59)); CHECK(at(19, 0));  CHECK(at(23, 59));
    CHECK(at(0, 0));    CHECK(at(6, 29));  CHECK(!at(6, 30));
    CHECK(!at(12, 0));
    /* a bedtime inside one day */
    bedtime_start = 13 * 60; bedtime_end = 15 * 60;
    CHECK(!at(12, 59)); CHECK(at(13, 0)); CHECK(at(14, 59));
    CHECK(!at(15, 0));  CHECK(!at(0, 0));
    /* never: switched off, start = end, or a clock that is not set */
    bedtime_on = false;                    CHECK(!at(14, 0));
    bedtime_on = true; bedtime_end = bedtime_start;
    CHECK(!at(13, 0));
    bedtime_end = 15 * 60; fake_valid = false;
    CHECK(!at(14, 0));
    fake_valid = true;                     CHECK(at(14, 0));

    /* Music is that folder at the top of the card and what is in it */
    CHECK(bedtime_music("/Music"));
    CHECK(bedtime_music("/Music/Album/01.mp3"));
    CHECK(bedtime_music("/music/a.mp3"));
    CHECK(!bedtime_music("/Musical/a.mp3"));
    CHECK(!bedtime_music("/Podcasts/Music/a.mp3"));
    CHECK(!bedtime_music("/Audiobooks/a.mp3"));
    CHECK(!bedtime_music("/"));

    /* a plugin's name on the list, from its path */
    CHECK(key("/.rockbox/rocks/games/2048.rock", "games/2048"));
    CHECK(key("/.ROCKBOX/rocks/apps/clock.ROCK", "apps/clock"));
    CHECK(key("/.rockbox/rocks/games/2048", NULL));
    CHECK(key("/.rockbox/rocks/.rock", NULL));
    CHECK(key("/.rockbox/rocksx/games/2048.rock", NULL));
    CHECK(key("/Music/games/2048.rock", NULL));
    CHECK(key("/.rockbox/rocks/games/"
              "a_name_far_too_long_for_the_list_of_plugins.rock", NULL));
    strcpy(plugins[0], "games/2048"); strcpy(plugins[1], "apps/clock");
    plugin_count = 2;
    CHECK(plugin_find("apps/clock") == 1);
    CHECK(plugin_find("GAMES/2048") == 0);
    CHECK(plugin_find("apps/lamp") == -1);
    CHECK(plugin_find("games/204") == -1);

    printf("logic test: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
C
} > "$T/t.c" || { echo "logic test: could not take the code out of kids_mode.c"; exit 1; }
"$CC" -std=gnu99 -Wall -o "$T/t.exe" "$T/t.c" || { echo "logic test: does not compile"; exit 1; }
"$T/t.exe"
