/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * TS17 USB RAM test (TS17_USB_RAMTEST, ts17.h): a test image, never a
 * release. Mass storage serves a 1 MiB RAM disk in place of the card and
 * the card is never written (sd-lark.c drops writes), so USB OUT DMA can be
 * tried where a fault costs nothing. The owner's rule: OUT DMA reaches a
 * real card only after this test has reproduced its old fault (about 1 in
 * 100 transfers wrong alongside the card's DMA, 2026-12-16) and then run
 * clean with the fix.
 *
 * The disk, laid out at every connection (FAT12, no partition table, one
 * 512-byte sector per cluster, label TS17RAMTEST):
 *   CONTROL.BIN  1 sector: the host writes "TSRC", seed, pass, mode, flags
 *                (little-endian words); mode is RT_ bits (xferstats-lark.h)
 *                and applies to the transfers that start after it
 *   STATS.TXT    8 KiB, made fresh whenever the host reads it
 *   DATA.BIN     960 KiB the host fills with sectors this file can check
 *                on its own: "TSRD", seed, sector index, pass, then 124
 *                xorshift32 words from those three
 * tools/ts17/usbramtest.cs drives it from Windows. Every DATA.BIN sector
 * that comes in is checked here, so a wrong one is caught as it arrives,
 * with the USB transfer that brought it (DMA or CPU, the mode, what the
 * endpoint held at the start); the host's read-back checks the way out.
 *
 * With RT_CARD_LOAD a thread keeps the card's DMA busy with reads (the
 * first 32 MiB, over and over), as the card's writes were when OUT DMA
 * failed. Reads only: the card is never written by this image.
 */
#include "config.h"
#include "system.h"
#include "kernel.h"
#include "thread.h"
#include "storage.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "xferstats-lark.h"

volatile uint32_t usb_ramtest_mode;

/* The disk's layout (sectors) */
#define RD_SECTOR       512
#define RD_FAT_LBA      1
#define RD_FAT_SECTORS  6           /* FAT12: 2041 entries */
#define RD_ROOT_LBA     7
#define RD_ROOT_ENTRIES 32
#define RD_DATA_LBA     9           /* cluster 2 */
#define RD_CONTROL_LBA  9
#define RD_STATS_LBA    10
#define RD_STATS_SECTORS 16
#define RD_TEST_LBA     26
#define RD_TEST_SECTORS 1920        /* 960 KiB */
#define RD_MIN_SECTORS  (RD_TEST_LBA + RD_TEST_SECTORS + 64)
#define RD_CLUSTER(lba) ((lba) - RD_DATA_LBA + 2)
#define FAT_DATE        0x5e21      /* 2027-01-01 */

#define CTL_MAGIC       0x43525354  /* "TSRC" */
#define CTL_RESET       1           /* flags: counters and errors cleared */
#define DATA_MAGIC      0x44525354  /* "TSRD" */

#define LOAD_SECTORS    32          /* 16 KiB, as mass storage's pieces */
#define LOAD_SPAN       65536       /* sectors: the card's first 32 MiB */

#define MAX_ERRORS      12
#define XFER_RING       8

struct rt_error {
    uint32_t lba;
    uint32_t piece_sector;      /* its place in the piece */
    uint32_t found[4];          /* magic, seed, index, pass */
    uint32_t want_pass;
    uint32_t first_bad;         /* byte offset of the first wrong word */
    uint32_t got_word, want_word;
    bool have_xfer;
    struct rt_xfer x;
};

static struct {
    uint32_t seed, pass, ctl_writes;
    uint32_t sectors, sectors_bad;
    uint32_t pieces_dma, pieces_cpu, pieces_unknown;
    uint32_t bad_dma, bad_cpu, bad_unknown;
    uint32_t bad_cbws, formats;
    uint32_t load_reads, load_errors;
    uint32_t errors;            /* recorded in error[] (at most MAX_ERRORS) */
    struct rt_error error[MAX_ERRORS];
} rt;

static unsigned char *disk;
static struct rt_xfer xfer_ring[XFER_RING];
static unsigned xfer_next;

static void load_start(void);

/* --- the disk ------------------------------------------------------------ */

static void put16(uint8_t *p, unsigned v)
{
    p[0] = v;
    p[1] = v >> 8;
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, v);
    put16(p + 2, v >> 16);
}

static uint32_t get32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void fat12_set(uint8_t *fat, unsigned n, unsigned v)
{
    uint8_t *p = fat + n * 3 / 2;
    if (n & 1) {
        p[0] = (p[0] & 0x0f) | ((v << 4) & 0xf0);
        p[1] = v >> 4;
    } else {
        p[0] = v;
        p[1] = (p[1] & 0xf0) | ((v >> 8) & 0x0f);
    }
}

static void fat12_chain(uint8_t *fat, unsigned lba, unsigned sectors)
{
    unsigned c = RD_CLUSTER(lba);
    for (unsigned i = 0; i < sectors; i++)
        fat12_set(fat, c + i, i + 1 < sectors ? c + i + 1 : 0xfff);
}

static void dirent(uint8_t *e, const char *name11, uint8_t attr,
                   unsigned lba, uint32_t size)
{
    memcpy(e, name11, 11);
    e[11] = attr;
    put16(e + 16, FAT_DATE);            /* created */
    put16(e + 18, FAT_DATE);            /* accessed */
    put16(e + 24, FAT_DATE);            /* written */
    if (lba) {
        put16(e + 26, RD_CLUSTER(lba));
        put32(e + 28, size);
    }
}

void usb_ramtest_format(unsigned char *d, unsigned int sectors)
{
    static bool load_started;

    disk = NULL;
    if (!d || sectors < RD_MIN_SECTORS)
        return;
    memset(d, 0, (size_t)sectors * RD_SECTOR);

    uint8_t *b = d;
    b[0] = 0xeb; b[1] = 0x3c; b[2] = 0x90;
    memcpy(b + 3, "MSDOS5.0", 8);
    put16(b + 11, RD_SECTOR);
    b[13] = 1;                          /* sectors per cluster */
    put16(b + 14, RD_FAT_LBA);          /* reserved sectors */
    b[16] = 1;                          /* FATs */
    put16(b + 17, RD_ROOT_ENTRIES);
    put16(b + 19, sectors);
    b[21] = 0xf8;
    put16(b + 22, RD_FAT_SECTORS);
    put16(b + 24, 32);                  /* sectors per track */
    put16(b + 26, 2);                   /* heads */
    b[36] = 0x80;
    b[38] = 0x29;
    put32(b + 39, 0x20261218);
    memcpy(b + 43, "TS17RAMTEST", 11);
    memcpy(b + 54, "FAT12   ", 8);
    b[510] = 0x55;
    b[511] = 0xaa;

    uint8_t *fat = d + RD_FAT_LBA * RD_SECTOR;
    fat12_set(fat, 0, 0xff8);
    fat12_set(fat, 1, 0xfff);
    fat12_chain(fat, RD_CONTROL_LBA, 1);
    fat12_chain(fat, RD_STATS_LBA, RD_STATS_SECTORS);
    fat12_chain(fat, RD_TEST_LBA, RD_TEST_SECTORS);

    uint8_t *root = d + RD_ROOT_LBA * RD_SECTOR;
    dirent(root, "TS17RAMTEST", 0x08, 0, 0);
    dirent(root + 32, "CONTROL BIN", 0x20, RD_CONTROL_LBA, RD_SECTOR);
    dirent(root + 64, "STATS   TXT", 0x20, RD_STATS_LBA,
           RD_STATS_SECTORS * RD_SECTOR);
    dirent(root + 96, "DATA    BIN", 0x20, RD_TEST_LBA,
           RD_TEST_SECTORS * RD_SECTOR);
    memset(d + RD_STATS_LBA * RD_SECTOR, ' ', RD_STATS_SECTORS * RD_SECTOR);

    /* a new connection: nothing is checked until CONTROL.BIN comes */
    rt.seed = 0;
    rt.formats++;
    disk = d;
    if (!load_started) {
        load_start();
        load_started = true;
    }
}

/* --- what comes in -------------------------------------------------------- */

void usb_ramtest_out_done(const struct rt_xfer *x)
{
    xfer_ring[xfer_next++ % XFER_RING] = *x;
}

/* The newest finished transfer into BUF */
static bool find_xfer(const unsigned char *buf, struct rt_xfer *out)
{
    bool found = false;
    int irq = disable_irq_save();
    for (unsigned i = 1; i <= XFER_RING; i++) {
        const struct rt_xfer *x = &xfer_ring[(xfer_next - i) % XFER_RING];
        if (x->buf == buf) {
            *out = *x;
            found = true;
            break;
        }
    }
    restore_irq(irq);
    return found;
}

static void control(const uint8_t *c)
{
    if (get32(c) != CTL_MAGIC)
        return;
    if (get32(c + 16) & CTL_RESET) {
        uint32_t ctl = rt.ctl_writes, formats = rt.formats;
        uint32_t reads = rt.load_reads, rerr = rt.load_errors;
        memset(&rt, 0, sizeof(rt));
        rt.ctl_writes = ctl;
        rt.formats = formats;
        rt.load_reads = reads;
        rt.load_errors = rerr;
        lark_xstats_reset();
    }
    rt.seed = get32(c + 4);
    rt.pass = get32(c + 8);
    usb_ramtest_mode = get32(c + 12) & RT_MODE_MASK;
    rt.ctl_writes++;
}

static uint32_t xorshift(uint32_t x)
{
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

/* The byte offset of the first wrong word of DATA.BIN sector IDX, or -1 */
static int check_sector(const uint32_t *w, uint32_t idx, uint32_t *got,
                        uint32_t *want)
{
    const uint32_t head[4] = { DATA_MAGIC, rt.seed, idx, rt.pass };
    for (int i = 0; i < 4; i++)
        if (w[i] != head[i]) {
            *got = w[i];
            *want = head[i];
            return i * 4;
        }
    uint32_t x = rt.seed ^ (idx * 0x9e3779b1u) ^ (rt.pass * 0x85ebca77u);
    if (!x)
        x = 1;
    for (int i = 4; i < RD_SECTOR / 4; i++) {
        x = xorshift(x);
        if (w[i] != x) {
            *got = w[i];
            *want = x;
            return i * 4;
        }
    }
    return -1;
}

void usb_ramtest_written(unsigned int sector, const unsigned char *data,
                         unsigned int count)
{
    struct rt_xfer x;
    bool have = find_xfer(data, &x);
    bool bad = false, checked = false;

    for (unsigned int i = 0; i < count; i++) {
        unsigned int lba = sector + i;
        const uint8_t *p = data + i * RD_SECTOR;
        if (lba == RD_CONTROL_LBA) {
            control(p);
            continue;
        }
        if (!rt.seed || lba < RD_TEST_LBA ||
            lba >= RD_TEST_LBA + RD_TEST_SECTORS)
            continue;
        uint32_t got, want;
        int off = check_sector((const uint32_t *)p, lba - RD_TEST_LBA,
                               &got, &want);
        rt.sectors++;
        checked = true;
        if (off < 0)
            continue;
        rt.sectors_bad++;
        bad = true;
        if (rt.errors < MAX_ERRORS) {
            struct rt_error *e = &rt.error[rt.errors++];
            e->lba = lba;
            e->piece_sector = i;
            memcpy(e->found, p, sizeof(e->found));
            e->want_pass = rt.pass;
            e->first_bad = off;
            e->got_word = got;
            e->want_word = want;
            e->have_xfer = have;
            if (have)
                e->x = x;
        }
    }
    if (!checked)
        return;
    if (!have) {
        rt.pieces_unknown++;
        rt.bad_unknown += bad;
    } else if (x.dma) {
        rt.pieces_dma++;
        rt.bad_dma += bad;
    } else {
        rt.pieces_cpu++;
        rt.bad_cpu += bad;
    }
}

void usb_ramtest_bad_cbw(void)
{
    rt.bad_cbws++;
}

/* --- the card's DMA, kept busy ---------------------------------------- */

static long load_stack[DEFAULT_STACK_SIZE / sizeof(long)];
static uint8_t load_buf[LOAD_SECTORS * RD_SECTOR] CACHEALIGN_ATTR;

static void load_thread(void)
{
    unsigned long lba = 0;
    while (1) {
        if (!(usb_ramtest_mode & RT_CARD_LOAD)) {
            sleep(HZ / 20);
            continue;
        }
        if (storage_read_sectors(IF_MD(0,) lba, LOAD_SECTORS, load_buf))
            rt.load_errors++;
        else
            rt.load_reads++;
        lba += LOAD_SECTORS;
        if (lba >= LOAD_SPAN)
            lba = 0;
    }
}

static void load_start(void)
{
    create_thread(load_thread, load_stack, sizeof(load_stack), 0,
                  "usb ramtest" IF_PRIO(, PRIORITY_BACKGROUND) IF_COP(, CPU));
}

/* --- what goes out ------------------------------------------------------ */

struct out {
    char *p;
    size_t left;
};

static void outf(struct out *o, const char *fmt, ...)
{
    va_list ap;
    if (o->left < 2)
        return;
    va_start(ap, fmt);
    int n = vsnprintf(o->p, o->left, fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    if ((size_t)n >= o->left)
        n = o->left - 1;
    o->p += n;
    o->left -= n;
}

static const char *mode_names(uint32_t m, char *buf, size_t len)
{
    static const char *const names[] = {
        "out-dma", "uncached", "drain-first", "bytewise", "single32",
        "reset-each", "card-load", "in-uncached", "in-no-commit",
    };
    struct out o = { buf, len };
    buf[0] = '\0';
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (m & (1u << i))
            outf(&o, "%s%s", o.p == buf ? "" : " ", names[i]);
    if (o.p == buf)
        outf(&o, "cpu");
    return buf;
}

void usb_ramtest_reading(unsigned int sector, unsigned int count)
{
    if (!disk || sector >= RD_STATS_LBA + RD_STATS_SECTORS ||
        sector + count <= RD_STATS_LBA)
        return;

    char *t = (char *)disk + RD_STATS_LBA * RD_SECTOR;
    const size_t size = RD_STATS_SECTORS * RD_SECTOR;
    struct out o = { t, size - 2 };
    char line[48], names[96];

    memset(t, ' ', size);
    outf(&o, "TS17 USB RAM test\r\n");
    outf(&o, "mode 0x%03lx (%s)\r\n", (unsigned long)usb_ramtest_mode,
         mode_names(usb_ramtest_mode, names, sizeof(names)));
    outf(&o, "seed 0x%08lx pass %lu control_writes %lu connections %lu\r\n",
         (unsigned long)rt.seed, (unsigned long)rt.pass,
         (unsigned long)rt.ctl_writes, (unsigned long)rt.formats);
    outf(&o, "sectors_checked %lu sectors_bad %lu\r\n",
         (unsigned long)rt.sectors, (unsigned long)rt.sectors_bad);
    outf(&o, "pieces_dma %lu bad %lu; pieces_cpu %lu bad %lu; "
         "pieces_unknown %lu bad %lu\r\n",
         (unsigned long)rt.pieces_dma, (unsigned long)rt.bad_dma,
         (unsigned long)rt.pieces_cpu, (unsigned long)rt.bad_cpu,
         (unsigned long)rt.pieces_unknown, (unsigned long)rt.bad_unknown);
    outf(&o, "bad_cbws %lu card_load_reads %lu card_load_errors %lu"
         " card_writes_dropped %lu\r\n",
         (unsigned long)rt.bad_cbws, (unsigned long)rt.load_reads,
         (unsigned long)rt.load_errors,
         (unsigned long)lark_xstats.wr_dropped);
    for (int i = 0, n = lark_xstats_line(0, NULL, 0); i < n; i++) {
        lark_xstats_line(i, line, sizeof(line));
        outf(&o, "%s\r\n", line);
    }
    for (uint32_t i = 0; i < rt.errors; i++) {
        const struct rt_error *e = &rt.error[i];
        outf(&o, "error %lu: lba %lu (DATA.BIN sector %lu, piece sector %lu):"
             " found %08lx %08lx index %lu pass %lu, want pass %lu;"
             " first bad byte %lu: %08lx, want %08lx\r\n",
             (unsigned long)i + 1, (unsigned long)e->lba,
             (unsigned long)(e->lba - RD_TEST_LBA),
             (unsigned long)e->piece_sector,
             (unsigned long)e->found[0], (unsigned long)e->found[1],
             (unsigned long)e->found[2], (unsigned long)e->found[3],
             (unsigned long)e->want_pass, (unsigned long)e->first_bad,
             (unsigned long)e->got_word, (unsigned long)e->want_word);
        if (e->have_xfer)
            outf(&o, "  transfer: %s, len %lu got %lu, mode 0x%03lx,"
                 " drained %lu, status at start 0x%02x, dma left %lu,"
                 " %lu us, status %d\r\n",
                 e->x.dma ? "DMA" : "CPU", (unsigned long)e->x.len,
                 (unsigned long)e->x.got, (unsigned long)e->x.mode,
                 (unsigned long)e->x.drained, e->x.cs,
                 (unsigned long)e->x.left, (unsigned long)e->x.us,
                 e->x.status);
        else
            outf(&o, "  transfer: not found\r\n");
    }
    *o.p = ' ';                         /* vsnprintf's terminator */
    t[size - 2] = '\r';
    t[size - 1] = '\n';
}

/* --- System > Debug > USB transfer stats ------------------------------- */

int usb_ramtest_line(int i, char *buf, size_t len)
{
    if (!buf || !len)
        return 8;
    switch (i) {
    case 0:
        snprintf(buf, len, "RAM test mode 0x%03lx",
                 (unsigned long)usb_ramtest_mode);
        break;
    case 1:
        snprintf(buf, len, " pass %lu, checked %lu",
                 (unsigned long)rt.pass, (unsigned long)rt.sectors);
        break;
    case 2:
        snprintf(buf, len, " bad sectors %lu",
                 (unsigned long)rt.sectors_bad);
        break;
    case 3:
        snprintf(buf, len, " DMA pieces %lu bad %lu",
                 (unsigned long)rt.pieces_dma, (unsigned long)rt.bad_dma);
        break;
    case 4:
        snprintf(buf, len, " CPU pieces %lu bad %lu",
                 (unsigned long)rt.pieces_cpu, (unsigned long)rt.bad_cpu);
        break;
    case 5:
        snprintf(buf, len, " bad CBWs %lu",
                 (unsigned long)rt.bad_cbws);
        break;
    case 6:
        snprintf(buf, len, " card reads %lu err %lu",
                 (unsigned long)rt.load_reads,
                 (unsigned long)rt.load_errors);
        break;
    case 7:
        snprintf(buf, len, " card writes dropped %lu",
                 (unsigned long)lark_xstats.wr_dropped);
        break;
    default:
        buf[0] = '\0';
        break;
    }
    return 8;
}
