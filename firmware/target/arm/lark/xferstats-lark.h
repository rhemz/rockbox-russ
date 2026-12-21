/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * TS17: where a USB mass storage write's time goes. The USB driver times
 * its bulk OUT data transfers, the card driver its writes and reads (in
 * microseconds, lark_xstats_usec()); System > Debug > USB transfer stats shows
 * them (xferstats-lark.c). Counters only: nothing here changes a transfer.
 *
 * Also the hooks of the USB RAM test image (TS17_USB_RAMTEST,
 * usb-ramtest-lark.c): mass storage serves a RAM disk, card writes are
 * dropped, and USB OUT DMA runs in the modes the host picks.
 */
#ifndef XFERSTATS_LARK_H
#define XFERSTATS_LARK_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

struct lark_xstats {
    /* USB bulk OUT data: EP2 transfers of 1 KiB and more, from the
     * driver's start to its completion (waiting for the host included) */
    uint32_t out_xfers, out_kib, out_us, out_max_us;
    uint32_t out_gaps, out_gap_us;  /* one's end to the next's start, < 1 s */
    uint32_t out_waiting;           /* began with a packet already waiting */
    uint32_t out_dma;               /* moved by DMA (RAM test image only) */
    uint32_t out_fail;              /* ended with an error or cancelled */
    uint32_t out_dma_stopped;       /* DMA stopped unfinished (bus reset) */
    /* card writes and reads (sd-lark.c transfer()), mutex wait excluded */
    uint32_t wr_calls, wr_blocks, wr_us, wr_max_us;
    uint32_t wr_data_us, wr_stop_us, wr_busy_us;    /* the parts of wr_us */
    uint32_t rd_calls, rd_blocks, rd_us;
    uint32_t wr_dropped;            /* RAM test image: card writes dropped */
};
extern struct lark_xstats lark_xstats;

void lark_xstats_reset(void);

/* Microseconds, for differences, right in interrupt handlers too */
uint32_t lark_xstats_usec(void);

/* Line I of the summary into BUF (at most 31 characters); returns the
 * number of lines */
int lark_xstats_line(int i, char *buf, size_t len);

#ifdef TS17_USB_RAMTEST
/* RAM test modes: bits of CONTROL.BIN's mode word, read when a transfer
 * starts. 0 = OUT by the CPU, as in normal builds. */
#define RT_OUT_DMA      0x01    /* OUT data (1 KiB and more) by DMA */
#define RT_UNCACHED     0x02    /* OUT DMA into PSRAM's uncached view, the
                                 * cache discarded around it */
#define RT_DRAIN_FIRST  0x04    /* packets already waiting taken by the CPU
                                 * before the DMA starts */
#define RT_BYTEWISE     0x08    /* OUT DMA byte by byte, as the boot ROM */
#define RT_SINGLE32     0x10    /* OUT DMA in single 32-bit transfers, not
                                 * stock's bursts */
#define RT_RESET_EACH   0x20    /* auto-transfer block reset before each OUT
                                 * transfer, as stock */
#define RT_CARD_LOAD    0x40    /* the card's DMA kept busy with reads */
#define RT_IN_UNCACHED  0x80    /* IN DMA from PSRAM's uncached view */
#define RT_IN_NO_COMMIT 0x100   /* IN DMA without writing the cache back
                                 * first (as normal builds, whose IN data
                                 * the card's DMA put there) */
#define RT_MODE_MASK    0x1ff

extern volatile uint32_t usb_ramtest_mode;

/* One finished USB OUT data transfer, as the driver saw it */
struct rt_xfer {
    const uint8_t *buf;
    uint32_t len;               /* asked for */
    uint32_t got;               /* received */
    uint32_t mode;              /* RT_ bits it ran with */
    uint32_t drained;           /* bytes the CPU took before the DMA */
    uint32_t left;              /* the DMA channel's count left at its end */
    uint32_t us;
    int status;
    uint8_t cs;                 /* the endpoint's status at the start */
    bool dma;
};

/* usb-drv-lark-dma.c, interrupt context */
void usb_ramtest_out_done(const struct rt_xfer *x);

/* usb_storage.c, USB thread */
void usb_ramtest_format(unsigned char *disk, unsigned int sectors);
void usb_ramtest_reading(unsigned int sector, unsigned int count);
void usb_ramtest_written(unsigned int sector, const unsigned char *data,
                         unsigned int count);
void usb_ramtest_bad_cbw(void);

/* The debug screen's lines after lark_xstats_line()'s */
int usb_ramtest_line(int i, char *buf, size_t len);
#endif /* TS17_USB_RAMTEST */

#endif /* XFERSTATS_LARK_H */
