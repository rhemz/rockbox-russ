/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * TS17 keys: six on the ladder, one on GPIO27 (active low) and the on/off
 * key (button-tengsen.c reads them); the headphone jack on GPIO63.
 *
 * On the USB screen (the host has the card, so nothing of Rockbox's is left
 * to save) two holds reach what the menus can't while a computer is
 * plugged in: on/off held 3 s reboots into USB download mode, play/pause
 * held 3 s switches to charge only until the cable comes out.
 */
#include "config.h"
#include "system.h"
#include "button.h"
#include "gpio-lark.h"
#include "button-tengsen.h"
#include "kernel.h"
#include "usb.h"
#include "boot-lark.h"

#define PIN_KEY_PAD  0x1800         /* reset default plus pull-up (0x800, L-F-0032) */
/* GPIO63 follows the jack only with pad bits 11:8 clear (config/ts17.h) */
#define HP_DETECT_PAD_CLEAR 0xf00u

#define USB_SCREEN_HOLD (3 * HZ)

/* Measured steps: Prev 0x0000, centre 0x083c, M 0x1078, Next 0x18e0,
 * Back 0x211c, Vol- 0x2954, none ~0x3190; limits halfway between. */
const struct tengsen_ladder_step tengsen_ladder[] =
{
    { 0x0400, BUTTON_LEFT },
    { 0x0c00, BUTTON_SELECT },
    { 0x1480, BUTTON_UP },
    { 0x1d00, BUTTON_RIGHT },
    { 0x2500, BUTTON_DOWN },
    { 0x2d00, BUTTON_VOL_DOWN },
};
const unsigned tengsen_ladder_steps = ARRAYLEN(tengsen_ladder);

void button_init_device(void)
{
    tengsen_ladder_init();
    lark_pin_mode(LARK_PAD_KEYS, PIN_KEY, PIN_KEY_PAD);
    lark_gpio_input(LARK_PAD_KEYS, PIN_KEY);
    lark_pin_mode(LARK_PAD_KEYS, PIN_HP_DETECT, lark_pin_ctl(PIN_HP_DETECT) &
                  LARK_PIN_PAD_MASK & ~HP_DETECT_PAD_CLEAR);
    lark_gpio_input(LARK_PAD_KEYS, PIN_HP_DETECT);
}

/* Low with headphones plugged in; button.c polls it (pause on unplug) */
bool headphones_inserted(void)
{
    return !lark_gpio_get(PIN_HP_DETECT);
}

int tengsen_board_keys(void)
{
    return lark_gpio_get(PIN_KEY) ? 0 : BUTTON_VOL_UP;
}

#if defined(HAVE_USB_POWER) && !defined(BOOTLOADER)
static long onoff_since, play_since;
static bool play_swallow;   /* play/pause kept from Rockbox until let go */

static int usb_screen_holds(int buttons)
{
    bool usb_screen = usb_exclusive_storage();

    if (usb_screen && (buttons & BUTTON_POWER)) {
        if (!onoff_since)
            onoff_since = current_tick | 1;
        else if (TIME_AFTER(current_tick, onoff_since + USB_SCREEN_HOLD)) {
            lark_next_boot_download_mode();
            system_reboot();
        }
    } else
        onoff_since = 0;

    if (play_swallow) {
        if (buttons & BUTTON_SELECT)
            buttons &= ~BUTTON_SELECT;
        else
            play_swallow = false;
    } else if (usb_screen && (buttons & BUTTON_SELECT)) {
        if (!play_since)
            play_since = current_tick | 1;
        else if (TIME_AFTER(current_tick, play_since + USB_SCREEN_HOLD)) {
            usb_power_only_now();
            play_swallow = true;
            play_since = 0;
            buttons &= ~BUTTON_SELECT;
        }
    } else
        play_since = 0;
    return buttons;
}
#endif

int button_read_device(void)
{
    /* A power-on press still held when Rockbox starts (the screen stays
     * dark ~2-3 s through the boot chain) is not a power-off: on/off counts
     * once it has been let go. */
    static bool onoff_released;
    int buttons = tengsen_read_keys();

    if (!(buttons & BUTTON_POWER))
        onoff_released = true;
    else if (!onoff_released)
        buttons &= ~BUTTON_POWER;
#if defined(HAVE_USB_POWER) && !defined(BOOTLOADER)
    buttons = usb_screen_holds(buttons);
#endif
    return buttons;
}
