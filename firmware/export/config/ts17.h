/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * TS17 ("HiFi Player W1"): Actions Lark SoC (chip ID 0x2351, Cortex-M4F),
 * ~505 KiB SRAM in six blocks, 4 MiB SPI NOR run in place through a 32 KiB
 * cache, ~30 GB card, colour LCD, five-way ring plus volume keys and a power
 * switch, headphone jack (no speaker), Bluetooth, FM radio, microphone.
 * A Tengsen player: what it shares with the TS28 is config/tengsen.h,
 * included at the end. Code: firmware/target/arm/lark/ (SoC),
 * tengsen/ (the family), tengsen/ts17/ (this player).
 *
 * Board facts come from the Lark clean room (L-F-nnnn) or from measurement,
 * not a schematic; GUESS marks a value neither has settled.
 */
#define MODEL_NAME   "TS17 (experimental)"
#define MODEL_NUMBER 254

#define BOOTFILE_EXT "ts17"

/* Same ring and centre as the YP3, so its keymaps and plugin layouts apply;
 * the volume keys also change the volume in lists (keymap-yp3.c) */
#define CONFIG_KEYPAD YP3_PAD
#define HAVE_VOLUME_IN_LIST
/* Its own keymap (apps/keymaps/keymap-ts17.c, chosen in apps/SOURCES): the
 * ring as the YP3's five keys, Vol+/Vol- the volume, on/off tapped Now
 * Playing from lists and the quickscreen from Now Playing, hold next the
 * quickscreen, hold previous the main menu */
#define HAVE_QUICKSCREEN
/* on/off held while plugging USB in is the way to download mode: it must
 * not also swap the USB mode (usb.c) */
#define USBPOWER_BTN_IGNORE BUTTON_POWER
/* key_text(): the keymap's words for Home, for the first-boot welcome and
 * plugins' start screens */
#define HAVE_KEY_TEXT

#define LCD_WIDTH       128     /* ST7735-type panel */
#define LCD_HEIGHT      160
#define LCD_DPI         100
#define IRAM_LCDFRAMEBUFFER __attribute__((section(".framebuffer"))) /* SRAM */

/* Album art, JPEG or BMP, scaled to the theme's box */
#define HAVE_ALBUMART
#define HAVE_BMP_SCALING
#define HAVE_JPEG

/* Audio: stock's speaker-amplifier pin, GPIO54, does not affect the
 * headphone output and is left alone. Headphone detect: GPIO63 as an input
 * with pad bits 11:8 clear (no pull) reads 0 with headphones in and 1 with
 * the jack empty (measured 2026-12-15 on a TS17, pause on unplug tested by
 * its owner); with the pad bits the boot leaves it stays high either way.
 * button-ts17.c sets it up. The DAC's output stage, connected
 * (audiohw-lark.c): */
#define HAVE_HEADPHONE_DETECTION
#define LARK_DAC_A0_CONNECTED 0x00e78fdfu
#define LARK_DAC_A1_CONNECTED 0x00030000u
/* Recording and the radio's audio: the ADC at 44.1 kHz (capture-lark.c),
 * the mic and the tuner's inputs in audio-tengsen.c */
#define INPUT_SRC_CAPS (SRC_CAP_MIC | SRC_CAP_FMRADIO)
#define HAVE_RECORDING
#define REC_SAMPR_CAPS SAMPR_CAP_44
#define REC_FREQ_DEFAULT REC_FREQ_44
#define REC_SAMPR_DEFAULT SAMPR_44

/* FM (config/tengsen.h): the antenna is on LNAP (RSSI 24 there against
 * 1-2 on LNAN or none, 2026-11-05) */
#define RDA5802_SYSCONFIG2_INIT 0x868F

/* Bluetooth: the SoC's controller (bt-lark.c) under Rockbox's host stack.
 * Its patch is a file in stock's file store, its address a stock setting;
 * both stay in NOR beside our image (stockfs-lark.c), read through a
 * window onto LARK_WINDOW_NOR. */
#define HAVE_BLUETOOTH
#define BT_LOCAL_NAME "Rockbox TS17"
#define LARK_WINDOW_NOR         0x1bb000    /* to 0x3bb000 */
#define LARK_STOCK_SDFS         0x1bb000    /* fw0_sdfs */
#define LARK_STOCK_NVRAM_USER   0x335000    /* 0x2000; searched first */
#define LARK_STOCK_NVRAM_FAC_RW 0x333000    /* 0x2000 */
#define LARK_STOCK_NVRAM_FAC    0x332000    /* 0x1000 */

#define BATTERY_CAPACITY_DEFAULT 300    /* not yet known */
#define BATTERY_CAPACITY_MIN     300
#define BATTERY_CAPACITY_MAX     300
#define BATTERY_CAPACITY_INC     0

#define USB_PRODUCT_ID 0x0002   /* pid.codes test ID */

/* Normal builds use usb-drv-lark-dma.c (firmware/SOURCES): EP1 bulk IN by
 * DMA (channel 5, IRQ 32), EP2 bulk OUT by the CPU (its DMA, channel 6,
 * corrupted data alongside the card's and stays off), several packet
 * buffers per endpoint. Mass storage moves each host request in 16 KiB
 * pieces, so the card works on one while USB moves the next; 64 KiB, the
 * default for SD, is the host's whole request and leaves no overlap.
 * Measured on a TS17: reads ~10.7 MiB/s, writes ~5.4 MiB/s. Dev builds
 * keep usb-drv-lark.c and its endpoints for the serial console. */
#ifndef TS17_DEV
#define USB_NUM_ENDPOINTS 3
#define USB_READ_BUFFER_SIZE  (16 * 1024)
#define USB_WRITE_BUFFER_SIZE (16 * 1024)
#endif

/* This build's defaults (the owner's choices, 2026-12-17) */
/* Voice menus off (a voice file still loads, so they can be switched on) */
#define DEFAULT_TALK_MENU           false
/* Plain black, no backdrop image */
#define DEFAULT_BACKDROP            "-"
/* With the screen off a key only lights it, unless music is playing */
#define DEFAULT_BL_FILTER_FFKP      BL_FILTER_FFKP_NOT_PLAYING
/* DAC volume at first start, centibels (lark_codec.h) */
#define LARK_VOLUME_DEFAULT         (-400)
/* Keyclick loudness for Weak, Moderate, Strong, in percent of Rockbox's:
 * chosen by ear at the -40 dB default (apps/misc.c) */
#define KEYCLICK_LEVEL_PCT          { 120, 140, 175 }

/* This player's pads, beside the family's (config/tengsen.h has the rules) */
#define TS17_PADS(X) \
    X(PIN_KEY,         27, KEYS)        /* low: Vol+ held (the one GPIO key): L-F-0031, measured */ \
    X(PIN_HP_DETECT,   63, KEYS)        /* low: headphones in, without the pad's pull: measured */
#define LARK_BOARD_PADS(X) TENGSEN_PADS(X) TS17_PADS(X)

/* The Lark chip code's switches, from this player's build switches */
/* main.c's boot hook runs the first-boot welcome plugin, which returns at
 * once when it has been shown for this release; not in dev builds nor the
 * simulator (as the YP3's) */
#if !defined(TS17_DEV) && !defined(SIMULATOR)
#define AUTOROCK     PLUGIN_APPS_DIR "/welcome.rock"
#define AUTOROCK_ARG "boot"
#endif

#ifdef TS17_DEV
#define LARK_DEV
#define DEV_CARD_DIR "/ts17test"    /* the dev shell's files on the card */
#endif
#ifdef TS17_RECOVERY_WATCHDOG
#define LARK_RECOVERY_WATCHDOG
#ifndef TS17_DEV
/* A release build powers off when anything goes wrong: never download mode
 * unasked, never a reboot into the same fault (system-lark.c) */
#define LARK_FAILSAFE
#endif
#endif

#include "tengsen.h"
