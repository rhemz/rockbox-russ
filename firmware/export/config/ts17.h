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
 * Playing from lists and the screen off on Now Playing, hold next the
 * quickscreen, hold previous the main menu */
#define HAVE_QUICKSCREEN
/* on/off tapped on Now Playing puts the screen out (ACTION_WPS_SCREEN_OFF);
 * on a dark screen on/off only lights it (button.c) */
#define HAVE_SCREEN_OFF_KEY
/* On a dark screen with a track loaded (playing or paused), previous,
 * play/pause and next control playback wherever the player is, as media
 * keys, and light the screen; Now Playing keeps its own (its holds seek).
 * button.c asks apps/misc.c (dark_media_key()) */
#define HAVE_DARK_MEDIA_KEYS
#define DARK_MEDIA_KEY_PREV      BUTTON_LEFT
#define DARK_MEDIA_KEY_PLAYPAUSE BUTTON_SELECT
#define DARK_MEDIA_KEY_NEXT      BUTTON_RIGHT
/* on/off held while plugging USB in is the way to download mode: it must
 * not also swap the USB mode (usb.c) */
#define USBPOWER_BTN_IGNORE BUTTON_POWER
/* key_text(): the keymap's words for Home, for the first-boot welcome and
 * plugins' start screens */
#define HAVE_KEY_TEXT
/* Kids mode (apps/kids_mode.c, docs/ts17/kids-mode.md): a player locked to
 * a short main menu and a few plugins until a parent enters the PIN */
#define HAVE_KIDS_MODE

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
/* The output stage comes up by the owner's own port's anti-pop sequence
 * (audiohw-lark.c): the plain power-up made seconds of noise in the
 * headphones at boot (k9, 2026-12-18) */
#define LARK_DAC_ANTIPOP
#define LARK_DAC_A0_CONNECTED 0x00e78fdfu
#define LARK_DAC_A1_CONNECTED 0x00030000u
/* Recording and the radio's audio: the ADC at 44.1 kHz (capture-lark.c),
 * the mic and the tuner's inputs in audio-tengsen.c */
#define INPUT_SRC_CAPS (SRC_CAP_MIC | SRC_CAP_FMRADIO)
#define HAVE_RECORDING
#define REC_SAMPR_CAPS SAMPR_CAP_44
#define REC_FREQ_DEFAULT REC_FREQ_44
#define REC_SAMPR_DEFAULT SAMPR_44
/* mpa.c: a start skip of exactly one frame (encoder delay + decoder latency
 * = 576 or 1152) is used up; upstream keeps it and plays nothing */
#define HAVE_MPA_WHOLE_FRAME_SKIP
/* playback.c: a song waiting for room keeps the codec it has buffered, it was
 * opened again at each try and the one before stayed open */
#define BUFFERED_CODEC_ONCE
/* A seek the codec never took is dropped as it exits (codec_thread.c): run
 * again, it could deadlock with the next seek */
#define CODEC_DROP_UNTAKEN_SEEK
/* file.c: a read or write of exactly one whole sector that is in the file's
 * cache returns its size, not 0 (a 512 byte playlist opened empty) */
#define FILE_CACHED_SECTOR_COUNTS
#define HAVE_FAT_REPAIRS        /* faults of the common FAT code (fat.c) */
/* metadata/mp4.c, libm4a: play fragmented MP4 (DASH and HLS downloads),
 * whose frame tables are spread through the file */
#define HAVE_MP4_FRAGMENTS
/* the same: an audiobook opens without its tables being read through */
#define HAVE_MP4_LONG_FILES
/* fat.c: a seek takes the disk cache once for each sector of the FAT */
#define HAVE_FAT_CHAIN_RUNS
#define HAVE_PLUGIN_REPAIRS     /* faults of the common plugins */
/* lib/ogg_skip.c: Opus, Speex and Vorbis step over comments of more than a page
 * (a cover) by the Ogg page headers. Read through, a 100 KB cover kept Opus
 * silent for 15 s */
#define OGG_SKIP_LARGE_COMMENTS
/* buffering.c: no new handle where a running read still writes, though the
 * codec has cut the file's tag off meanwhile */
#define BUFFERING_RESERVES_RUNNING_READ
/* playback.c: a song that finds no room because the cover kept from the songs
 * before it lies in the way is loaded to its end without that cover. It was
 * skipped (a WMA after an MP3 of the same folder; more rarely without a change
 * of codec), or if it was its cuesheet that found none, playback stood still */
#define KEPT_COVER_MAKES_ROOM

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

/* The USB RAM test image (EXTRA_DEFINES -DTS17_USB_RAMTEST; a test image,
 * never a release): mass storage serves a 1 MiB RAM disk in place of the
 * card, card writes are dropped (sd-lark.c), and USB OUT DMA runs in the
 * modes the host picks through the disk's CONTROL.BIN, its results in
 * STATS.TXT (usb-ramtest-lark.c, tools/ts17/usbramtest.cs). The owner's
 * rule: OUT DMA reaches a real card only after this test has reproduced
 * its old fault and then run clean. */
#ifdef TS17_USB_RAMTEST
#ifdef TS17_DEV
#error "TS17_USB_RAMTEST needs the normal USB driver (usb-drv-lark-dma.c)"
#endif
#define USB_USE_RAMDISK
/* the disk's 1 MiB comes from playback's buffer, which an ordinary
 * allocation can't make it give up (usb_storage.c) */
#define USB_STORAGE_ALLOC_HARD
#endif

/* From config/yp3.h, which the owner's own port (k1-k8) was built on, each
 * for the reason given there; without them on k9 (2026-12-18). Not
 * TAGCACHE_LOWMEM any more (k10-k11: the database built without a reboot):
 * since k12 the owner prefers the full database (Export/Import, the
 * Auto-Resume menu, PictureFlow's database) and a reboot to commit it, as
 * upstream has it (2026-12-21). */
/* - the ring outlasts ~280 ms of CPU-bound work in another thread: long
 *   directory scans yield per entry */
#define HAVE_FS_SCAN_YIELD
/* - no forced free-space recount (System > Running Time/Info): it reads
 *   the whole FAT (~35 s on a 32 GB card), freezing the UI and starving
 *   playback; FSInfo and allocations keep the count */
#define HAVE_NO_FREE_RECOUNT
/* - a seek on a track not loaded yet ends seek mode (else a hold-seek then
 *   a skip could leave playback paused for good) */
#define PLAYBACK_SEEK_UNLOADED_ENDS_FFRW
/* - yes/no prompts wrap at spaces on this narrow screen */
#define HAVE_YESNO_WORDWRAP

/* Windows' Eject (every LUN ejected) leaves the USB screen for charge only
 * until unplugged, as play/pause held on it does (usb_storage.c) */
#define USB_LEAVE_ON_EJECT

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
 * chosen by ear (apps/misc.c); about 2 dB under the old port's 120/140/175,
 * which sounded louder on this build's output (owner, 2026-12-18) */
#define KEYCLICK_LEVEL_PCT          { 95, 110, 140 }
/* Keyclicks in menus, lists and plugins only: none on Now Playing or the
 * radio screen, lit or dark (apps/misc.c) */
#define KEYCLICK_NOT_ON_PLAYERS
/* A clock that lost its time (first start, or the cell ran flat) starts
 * here, not at 2000-01-01 (rtc-lark.c) */
#define LARK_RTC_START_YEAR         2027

/* This player's pads, beside the family's (config/tengsen.h has the rules) */
#define TS17_PADS(X) \
    X(PIN_KEY,         27, KEYS)        /* low: Vol+ held (the one GPIO key): L-F-0031, measured */ \
    X(PIN_HP_DETECT,   63, KEYS)        /* low: headphones in, without the pad's pull: measured */
#define LARK_BOARD_PADS(X) TENGSEN_PADS(X) TS17_PADS(X)

/* The Lark chip code's switches, from this player's build switches */
/* No first-boot welcome (the owner's choice): no AUTOROCK boot hook, and
 * the welcome plugin is not built (apps/plugins/SOURCES) */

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
