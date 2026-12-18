/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * TS17: USB and card transfer timing (xferstats-lark.h), as lines for
 * System > Debug > USB transfer stats and the RAM test's STATS.TXT.
 */
#include "config.h"
#include "system.h"
#include "kernel.h"
#include <stdio.h>
#include <string.h>
#include "regs/cortex-m/cm_scb.h"
#include "regs/cortex-m/cm_systick.h"
#include "xferstats-lark.h"

struct lark_xstats lark_xstats;

/* As lark_usec(), but right in an interrupt handler too. There SysTick
 * can have reloaded with its interrupt still pending: current_tick is not
 * yet counted, and lark_usec() reads up to a tick (10 ms) early, so a
 * difference came out "negative" (seen 2026-12-18, the RAM test's first
 * runs). A pending SysTick with the count in the tick's first half means
 * that reload has happened. */
uint32_t lark_xstats_usec(void)
{
    int irq = disable_irq_save();
    long tick = current_tick;
    uint32_t reload = reg_readf(CM_SYSTICK_RVR, VALUE) + 1;
    uint32_t now = reg_readf(CM_SYSTICK_CVR, VALUE);
    bool pending = reg_readf(CM_SCB_ICSR, PENDSTSET);
    restore_irq(irq);

    if (pending && now >= reload / 2)
        tick++;
    now = MIN(now, reload - 1);
    return (uint32_t)tick * (1000000 / HZ) +
           (reload - 1 - now) / (reload / (1000000 / HZ));
}

void lark_xstats_reset(void)
{
    int irq = disable_irq_save();
    memset(&lark_xstats, 0, sizeof(lark_xstats));
    restore_irq(irq);
}

static unsigned long avg(uint32_t total, uint32_t n)
{
    return n ? total / n : 0;
}

/* tenths of a MB/s (bytes per microsecond) */
static unsigned long rate10(uint64_t bytes, uint32_t us)
{
    return us ? (unsigned long)(bytes * 10 / us) : 0;
}

int lark_xstats_line(int i, char *buf, size_t len)
{
    const struct lark_xstats *s = &lark_xstats;
    unsigned long r;

    if (!buf || !len)
        return 14;
    switch (i) {
    case 0:
        snprintf(buf, len, "USB OUT data: %lu xfers",
                 (unsigned long)s->out_xfers);
        break;
    case 1:
        r = rate10((uint64_t)s->out_kib * 1024, s->out_us);
        snprintf(buf, len, " %lu KiB, %lu.%lu MB/s",
                 (unsigned long)s->out_kib, r / 10, r % 10);
        break;
    case 2:
        snprintf(buf, len, " avg %lu us, max %lu us",
                 avg(s->out_us, s->out_xfers), (unsigned long)s->out_max_us);
        break;
    case 3:
        snprintf(buf, len, " gap avg %lu us (%lu)",
                 avg(s->out_gap_us, s->out_gaps), (unsigned long)s->out_gaps);
        break;
    case 4:
        snprintf(buf, len, " waiting %lu, by DMA %lu",
                 (unsigned long)s->out_waiting, (unsigned long)s->out_dma);
        break;
    case 5:
        snprintf(buf, len, " failed %lu, DMA stopped %lu",
                 (unsigned long)s->out_fail,
                 (unsigned long)s->out_dma_stopped);
        break;
    case 6:
        snprintf(buf, len, "Card writes: %lu calls",
                 (unsigned long)s->wr_calls);
        break;
    case 7:
        r = rate10((uint64_t)s->wr_blocks * 512, s->wr_us);
        snprintf(buf, len, " %lu blocks, %lu.%lu MB/s",
                 (unsigned long)s->wr_blocks, r / 10, r % 10);
        break;
    case 8:
        snprintf(buf, len, " avg %lu us, max %lu us",
                 avg(s->wr_us, s->wr_calls), (unsigned long)s->wr_max_us);
        break;
    case 9:
        r = rate10((uint64_t)s->wr_blocks * 512, s->wr_data_us);
        snprintf(buf, len, " data alone %lu.%lu MB/s", r / 10, r % 10);
        break;
    case 10:
        snprintf(buf, len, " stop avg %lu us",
                 avg(s->wr_stop_us, s->wr_calls));
        break;
    case 11:
        snprintf(buf, len, " busy avg %lu us",
                 avg(s->wr_busy_us, s->wr_calls));
        break;
    case 12:
        snprintf(buf, len, "Card reads: %lu calls",
                 (unsigned long)s->rd_calls);
        break;
    case 13:
        r = rate10((uint64_t)s->rd_blocks * 512, s->rd_us);
        snprintf(buf, len, " %lu blocks, %lu.%lu MB/s",
                 (unsigned long)s->rd_blocks, r / 10, r % 10);
        break;
    default:
        buf[0] = '\0';
        break;
    }
    return 14;
}
