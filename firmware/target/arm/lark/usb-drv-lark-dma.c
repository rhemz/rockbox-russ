/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Actions Lark USB device driver: the SoC's "AOTG" controller at
 * 0x40050000, IRQ 11. EP0 control; EP1 bulk IN and EP2 bulk OUT, as stock
 * and the boot ROM use them: the two with DMA. Whole-packet transfers from
 * aligned buffers go by DMA (channels 5 and 6), the rest by programmed I/O
 * through the endpoint FIFO ports, from the interrupt handler.
 *
 * Facts: rockbox-ts17 docs/hardware.md "USB", measured on a TS17 with RAM
 * tests from download mode. Built for the TS17's normal builds in place of
 * usb-drv-lark.c (firmware/SOURCES); dev builds keep that one, whose serial
 * console needs more endpoints. Registers are reached by address here, so
 * this file stands apart from lark.h's names.
 *
 * The controller answers SET_ADDRESS by itself, status stage included. It
 * ends every other control transfer (the status stage) when EP0CS bit 1 is
 * written: after the last IN data packet has gone, or at once for a request
 * without data.
 */
#include "config.h"
#include "system.h"
#include "kernel.h"
#include "usb.h"
#include "usb_ch9.h"
#include "usb_drv.h"
#include "usb_core.h"
#include "xferstats-lark.h"

/* The registers outside the controller this driver touches */
#define UREG32(a)           (*(volatile uint32_t *)(a))
#define UD_RMU_MRCR0        0x40000000      /* 1 = out of reset */
#define UD_CMU_DEVCLKEN0    0x40001004
#define UD_CMU_MEMCLKSRC1   0x400010c4
#define UD_PMU_DET          0x40004010
#define UD_PMU_DET_DC5V     (1u << 0)       /* USB power in */
#define UD_DMA_PEND         0x4001c000      /* bit n done, n + 16 half; write 1 clears */
#define UD_DMA_IE           0x4001c004
#define UD_DMA_CH(n)        (0x4001c000 + 0x100 * ((n) + 1))
#define UD_DMA_CTL(n)       (UD_DMA_CH(n) + 0x00)
#define UD_DMA_START(n)     (UD_DMA_CH(n) + 0x04)   /* bit 0: start, reads 1 while busy */
#define UD_DMA_SADDR(n)     (UD_DMA_CH(n) + 0x08)
#define UD_DMA_DADDR(n)     (UD_DMA_CH(n) + 0x10)
#define UD_DMA_LEN(n)       (UD_DMA_CH(n) + 0x18)   /* bytes */
#define UD_DMA_CTL_TO_DEV(line)   ((line) << 8 | 0x8000)  /* memory to peripheral */
#define UD_DMA_CTL_FROM_DEV(line) ((line) | 0x80)         /* peripheral to memory */
#define UD_DMA_CTL_SINGLE   (1u << 17)      /* one transfer per request, no bursts */
#define UD_DMA_CTL_W32      (0u << 20)
#define UD_IRQ_DMA(ch)      (27 + (ch))

/* Waits in milliseconds (bring-up and power-down only) */
#define mdelay(ms)          udelay((ms) * 1000)

#define REG8(o)         (*(volatile uint8_t *)(0x40050000 + (o)))
#define REG16(o)        (*(volatile uint16_t *)(0x40050000 + (o)))
#define REG32(o)        (*(volatile uint32_t *)(0x40050000 + (o)))

#define OUT0BC          0x000   /* write 0: take the next EP0 OUT packet */
#define IN0BC           0x001   /* write: send the EP0 IN buffer */
#define EP0CS           0x002
#define OUTBC(n)        (0x008 + 8 * ((n) - 1))     /* 16 bits */
#define OUTCON(n)       (0x00a + 8 * ((n) - 1))
#define OUTCS(n)        (0x00b + 8 * ((n) - 1))
#define INBC(n)         (0x00c + 8 * ((n) - 1))     /* 16 bits */
#define INCON(n)        (0x00e + 8 * ((n) - 1))
#define INCS(n)         (0x00f + 8 * ((n) - 1))
#define FIFO(n)         (0x080 + 4 * (n))
#define EP0IN_BUF       0x100
#define EP0OUT_BUF      0x140
#define SETUPDAT        0x180
#define IN07IRQ         0x188
#define OUT07IRQ        0x18a
#define USBIRQ          0x18c
#define IN07IEN         0x194
#define OUT07IEN        0x196
#define USBIEN          0x198
#define EPRST           0x1a2
#define USBCS           0x1a3
#define FIFOCTRL        0x1a8
#define OTGIRQ          0x1bc
#define OUTMPS(n)       (0x1e0 + 2 * (n))           /* 16 bits */
#define INMPS(n)        (0x3e0 + 2 * (n))           /* 16 bits */
#define OUTSTART(n)     (0x304 + 4 * ((n) - 1))
#define INSTART(n)      (0x344 + 4 * ((n) - 1))
#define USBEIRQ         0x400
#define USBEIRQ2        0x401   /* bit 2 set after a DMA transfer; the ROM writes it back */
#define AUTO_IN         0x430   /* EP1 IN auto-transfer: control, count at +4..+6 */
#define AUTO_OUT        0x444   /* EP2 OUT */
#define U420            0x420
#define U421            0x421
#define PHY_BUSY        0x422
#define PHY_POWER       0x423
#define PHY_CTRL        0x424
#define PHY_DATA        0x425
#define U426            0x426
#define U428            0x428

#define EP0CS_STALL     0x01
#define EP0CS_DONE      0x02    /* end the control transfer */
#define EP0CS_INBUSY    0x04
#define CS_BUSY         0x02    /* IN: packet queued; OUT: armed */
#define CON_EN          0x80
#define CON_STALL       0x40
#define IRQ_SETUP       0x01
#define IRQ_SUSPEND     0x08
#define IRQ_RESET       0x10
#define IRQ_HS          0x20
#define CS_DISCONNECT   0x40
#define CS_HIGHSPEED    0x02
#define RST_IN          0x10
#define RST_FIFO        0x20
#define RST_TOGGLE      0x40
#define EIRQ_ENABLE     0x08
#define EIRQ_PENDING    0x80

#define UD_IRQ_USB      11
#define CLK_USB         (1u << 10)  /* CMU_DEVCLKEN0 */
#define RST_USB_A       (1u << 11)  /* RMU_MRCR0, pulsed first */
#define RST_USB_B       (1u << 10)
#define MEMSRC_USB      0x100

#define EP0_MPS         64
#define TRANSFER_TIMEOUT (HZ * 5)

/* FIFO start of each endpoint: room for up to 4 buffers of 512 bytes
 * each, inside the 0x0000-0x1dff stock uses. Control bits 1:0 hold the
 * number of buffers - 1 (the ROM's IN1 uses 2); an IN endpoint's status
 * [3:2] then counts its free buffers - 1 and bit 1 says none is free
 * (ramtest/usb.c). Several IN buffers keep a packet ready when the host
 * asks: with one, each packet waits a microframe (~4 MB/s at most). */
static const uint16_t fifo_in[USB_NUM_ENDPOINTS] = { 0, 0x0000, 0x1200 };
static const uint16_t fifo_out[USB_NUM_ENDPOINTS] = { 0, 0x1000, 0x0800 };
/* Stock's starts (IN1 0, OUT1 0x1000, OUT2 0x800, IN2 0x1200); EP2 OUT at
 * 0x1800 read back commands with a bad signature (2026-12-16) */
#define IN_BUFS         3
/* OUT endpoints run in the FIFO's auto mode (+0x1a8 bit 5), as stock pairs
 * it with double buffering: each buffer is armed once at the start; reading
 * a packet's last byte through the FIFO port hands its buffer back; status
 * bit 1 clear means a packet is waiting ([3:2] counts more). Re-arming by
 * hand on top of that lost a packet; armed this way the RAM test took
 * multi-sector writes byte-exact (ramtest/usb.c, 2026-12-16). Packets can
 * now come in before they are asked for: they wait in the FIFO. */
#define OUT_BUFS        2

/* DMA (as stock's driver and the boot ROM's download mode use it;
 * measured with ramtest/usb.c, 2026-12-16: READ(10) and WRITE(10) data
 * byte-exact both ways). EP1 IN and EP2 OUT each have an auto-transfer
 * block: with the endpoint's FIFO in auto mode (+0x1a8 bit 5), write 0x80
 * then 0 to reset it, the byte count to +4..+6, then 1 to start (32-bit
 * DMA). A DMA_0 channel on request line 4 then moves the bytes between
 * memory and the FIFO port (IN CTL 0x8400, OUT 0x84). It is done when the
 * channel is; for IN the last packets may still wait in the FIFO, so the
 * FIFO stays in auto mode until a transfer by programmed I/O needs it
 * back, once it has emptied (as the ROM waits before leaving auto mode). */
#define DMA_EP_IN       1
#define DMA_EP_OUT      2
#define DMA_CH_IN       5       /* SD uses 4, audio 2 */
#define DMA_CH_OUT      6
#define DMA_LINE_USB    4
#define DMA_MAX         0x10000 /* stock caps a transfer there */

/* Counters (usb_stat[]): readable with a debugger */
enum {
    R_USB = 96,         /* 0x5553 << 16 | state bits */
    R_USB_RESETS, R_USB_SETUPS, R_USB_SETUP0,
    R_USB_DMA,          /* transfers by DMA: OUT << 16 | IN (16 bits each) */
    R_USB_IN_PKTS, R_USB_OUT_PKTS, R_USB_DONE, R_USB_CANCELS,
    R_USB_SPEED, R_USB_IRQS, R_USB_STALLS, R_USB_STRAY, R_USB_INITS,
    R_USB_ERROR, R_USB_LAST
};
static uint32_t usb_stat[R_USB_LAST + 1];
#define ST_ON           0x01
#define ST_CONNECTED    0x02
#define ST_CONFIGURED   0x04
#define ST_HIGHSPEED    0x08

struct ep_state {
    struct semaphore done;
    uint8_t *buf;
    uint32_t length;
    uint32_t progress;
    uint16_t mps;
    int status;
    bool active;
    bool blocking;
    bool zlp;           /* EP0 IN: a zero-length packet still to send */
    bool dma;           /* the DMA is moving this transfer */
    uint32_t t0;        /* bulk OUT data: lark_xstats_usec() at the start */
#ifdef TS17_USB_RAMTEST
    uint32_t mode;      /* RT_ bits this transfer runs with */
    uint32_t drained;   /* bytes the CPU took before the DMA started */
    uint32_t dma_left;  /* the DMA channel's count left when it ended */
    uint8_t *dma_buf;   /* what the DMA moves */
    uint32_t dma_len;
    uint8_t cs0;        /* the endpoint's status at the start */
#endif
};

struct usb_drv_ep_spec usb_drv_ep_specs[USB_NUM_ENDPOINTS];
uint8_t usb_drv_ep_specs_flags = 0;

static struct ep_state eps[USB_NUM_ENDPOINTS][2];   /* [ep][DIR_OUT/DIR_IN] */
static bool ready;              /* clocked and set up: registers usable */
static bool in_auto;            /* EP1 IN's FIFO still in auto mode after DMA */
static uint16_t setup_wlength;
static uint32_t out_end_us;     /* when the last bulk OUT data transfer ended */
static bool out_end_valid;

static void report_state(void)
{
    uint32_t st = 0;
    if (ready) {
        st |= ST_ON;
        if (!(REG8(USBCS) & CS_DISCONNECT))
            st |= ST_CONNECTED;
        if (REG8(USBCS) & CS_HIGHSPEED)
            st |= ST_HIGHSPEED;
    }
    if (eps[1][DIR_IN].mps || eps[2][DIR_IN].mps)
        st |= ST_CONFIGURED;
    usb_stat[R_USB] = 0x55530000 | st;
}

/* --- controller --------------------------------------------------------- */

/* PHY register: the value, then the address nibbles, each latched by a
 * rising bit 4, low nibble first; bit 7 of the control register kept. */
static void phy_write(uint8_t reg, uint8_t val)
{
    uint8_t keep = REG8(PHY_CTRL) & 0x80;
    REG8(PHY_DATA) = val;
    REG8(PHY_CTRL) = keep | (reg & 0xf);        udelay(5);
    REG8(PHY_CTRL) = keep | (reg & 0xf) | 0x10; udelay(5);
    REG8(PHY_CTRL) = keep | (reg >> 4);         udelay(5);
    REG8(PHY_CTRL) = keep | (reg >> 4) | 0x10;  udelay(5);
}

static void ep_reset(uint8_t sel, uint8_t what)
{
    REG8(EPRST) = sel;
    REG8(EPRST) = REG8(EPRST) | what;
}

/* Stock's order: between the reset pulses and the PHY coming up, no
 * controller register (+0x000-0x41f) is touched; one write there hung the
 * CPU (ramtest/usb.c). */
static void controller_on(void)
{
    REG8(U421) = 0x1f;
    UREG32(UD_CMU_MEMCLKSRC1) |= MEMSRC_USB;
    UREG32(UD_CMU_DEVCLKEN0) |= CLK_USB;
    UREG32(UD_RMU_MRCR0) &= ~RST_USB_A;
    UREG32(UD_RMU_MRCR0) |= RST_USB_A;
    UREG32(UD_RMU_MRCR0) &= ~RST_USB_B;
    UREG32(UD_RMU_MRCR0) |= RST_USB_B;

    REG8(PHY_POWER) = 0xc0;
    mdelay(10);
    REG8(U426) = 0x80;
    REG8(U428) = (REG8(U428) & 0x80) | 0x50;
    mdelay(10);
    for (int i = 0; (REG8(PHY_BUSY) & 1) && i < 100; i++)
        mdelay(1);

    REG8(U420) = 0x0c;
    REG8(U421) = 0x10;
    phy_write(0xe1, 0x63);
    mdelay(10);
    phy_write(0x84, 0x1a);
    phy_write(0xe7, 0x0b);
    phy_write(0xe7, 0x0f);
    phy_write(0xe3, 0x1e);
    phy_write(0xe2, 0x8c);
    phy_write(0x91, 0x06);
    REG8(USBCS) |= CS_DISCONNECT;               /* off the bus until attach */
}

/* Stock's disable order, less its second PHY power-up. */
static void controller_off(void)
{
    REG8(USBCS) |= CS_DISCONNECT;
    mdelay(2);
    phy_write(0xe7, 0x00);
    REG8(PHY_POWER) = 0;
    REG8(U428) &= ~0x40;
    UREG32(UD_CMU_DEVCLKEN0) &= ~CLK_USB;
    UREG32(UD_CMU_MEMCLKSRC1) &= ~MEMSRC_USB;
}

/* The controller's interrupt and its two DMA channels' (IRQ 27 + channel) */
void usb_drv_int_enable(bool enable)
{
    uint32_t bit = 1u << UD_IRQ_USB;
    uint32_t dma = 1u << (UD_IRQ_DMA(DMA_CH_IN) - 32) |
                   1u << (UD_IRQ_DMA(DMA_CH_OUT) - 32);
    if (enable) {
        UREG32(0xe000e280) = bit;             /* NVIC_ICPR0 */
        UREG32(0xe000e284) = dma;             /* NVIC_ICPR1 */
        UREG32(0xe000e100) = bit;             /* NVIC_ISER0 */
        UREG32(0xe000e104) = dma;             /* NVIC_ISER1 */
    } else {
        UREG32(0xe000e180) = bit;             /* NVIC_ICER0 */
        UREG32(0xe000e184) = dma;             /* NVIC_ICER1 */
    }
}

/* --- FIFO data ---------------------------------------------------------- */

static void fifo_write(unsigned n, const uint8_t *p, uint32_t k)
{
    volatile uint32_t *port = &REG32(FIFO(n));
    if (!((uintptr_t)p & 3)) {
        const uint32_t *w = (const uint32_t *)p;
        for (; k >= 4; k -= 4)
            *port = *w++;
        p = (const uint8_t *)w;
    }
    while (k--)
        REG8(FIFO(n)) = *p++;
}

static void fifo_read(unsigned n, uint8_t *p, uint32_t k)
{
    volatile uint32_t *port = &REG32(FIFO(n));
    if (!((uintptr_t)p & 3)) {
        uint32_t *w = (uint32_t *)p;
        for (; k >= 4; k -= 4)
            *w++ = *port;
        p = (uint8_t *)w;
    }
    while (k--)
        *p++ = REG8(FIFO(n));
}

/* --- DMA ---------------------------------------------------------------- */

#define DMA_BITS(ch)    (1u << (ch) | 1u << ((ch) + 16))
#define FIFO_ADDR(n)    (0x40050000 + FIFO(n))

/* Whole packets, from aligned RAM the DMA reaches (as sd-ts17.c): SRAM
 * below the USB controller's bank, the data banks, the main RAM. OUT only
 * from two packets up: the DMA waits for every byte asked for, and a
 * one-packet receive may end short (mass storage asks 512 bytes for each
 * 31-byte command, which hung the first try). */
static bool dma_usable(unsigned n, bool in, const void *p, uint32_t len)
{
    uintptr_t a = (uintptr_t)p;
    /* OUT by DMA is OFF: in Rockbox (card DMA running alongside) it now and
     * then finished a transfer with data that was not the host's (stale
     * FIFO contents: a mass storage write put earlier data on the card),
     * lost 64 bytes, or left them for the next command (2026-12-16, burst
     * and single transfers both; hardware.md "USB"). Not understood yet.
     * Only the USB RAM test image (no card writes) turns it on, for the
     * modes its host asks for (usb-ramtest-lark.c). */
#ifdef TS17_USB_RAMTEST
    if (!in && !(usb_ramtest_mode & RT_OUT_DMA))
        return false;
#else
    if (!in)
        return false;
#endif
    if (n != (in ? DMA_EP_IN : DMA_EP_OUT) || !len || len > DMA_MAX ||
        (len & 511) || (a & 3) || (!in && len < 1024))
        return false;
    return (a >= 0x01000000 && a + len <= 0x0101c000) ||
           (a >= 0x01068000 && a + len <= 0x0107e000) ||
           (a >= 0x18000000 && a + len <= 0x18400000);
}

/* MODE: the RAM test's RT_ bits (0 in other builds). The address the DMA
 * is given is the buffer's own: in PSRAM, its cached view (upstream's
 * drivers give the DMA the uncached view, lark_dma_address(), with the
 * cache written back or discarded around it: system-target.h; the RAM
 * test's RT_UNCACHED and RT_IN_UNCACHED try that here). */
static void dma_go(unsigned n, bool in, uint8_t *buf, uint32_t len,
                   uint32_t mode)
{
    unsigned ch = in ? DMA_CH_IN : DMA_CH_OUT, blk = in ? AUTO_IN : AUTO_OUT;
    uint32_t addr = (uintptr_t)buf;
    bool reset = in;
    uint8_t go = 1;                     /* 32-bit transfers */
    uint32_t out_ctl = UD_DMA_CTL_FROM_DEV(DMA_LINE_USB);  /* stock's bursts */

    (void)mode;
#ifdef TS17_USB_RAMTEST
    eps[n][in].dma_buf = buf;
    eps[n][in].dma_len = len;
    /* IN: the RAM disk's data comes through the CPU (memcpy), so it may
     * sit in the cache: written back first unless the mode says not */
    if (in && !(mode & RT_IN_NO_COMMIT))
        commit_dcache_range(buf, len);
    if (in && (mode & RT_IN_UNCACHED))
        addr = lark_dma_address(buf);
    if (!in) {
        if (mode & RT_UNCACHED) {
            discard_dcache_range(buf, len);
            addr = lark_dma_address(buf);
        }
        reset = mode & RT_RESET_EACH;
        if (mode & RT_BYTEWISE) {
            go = 0x11;                  /* the boot ROM's */
            out_ctl = 0x220084;         /* byte-wide single transfers */
        } else if (mode & RT_SINGLE32) {
            out_ctl |= UD_DMA_CTL_SINGLE;
        }
    }
#endif

    /* IN: reset the auto-transfer block first, as stock. OUT: no reset
     * between transfers, as the boot ROM (only after enabling auto mode:
     * usb_drv_ep_init): with stock's reset, 1 in ~100 OUT transfers that
     * began with packets waiting lost 64 bytes and hung (2026-12-16). */
    if (reset)
        REG8(blk) = 0x80;
    REG8(blk) = 0;
    REG8(blk + 4) = len;
    REG8(blk + 5) = len >> 8;
    REG8(blk + 6) = (len >> 16) | (in ? 2 : 0);     /* as stock */
    if (in)
        REG8(blk + 0xa) = 0;
    REG8(blk) = go;

    UREG32(UD_DMA_START(ch)) &= ~1u;
    UREG32(UD_DMA_PEND) = DMA_BITS(ch);
    if (in) {
        UREG32(UD_DMA_CTL(ch)) =
            UD_DMA_CTL_TO_DEV(DMA_LINE_USB) | UD_DMA_CTL_W32;
        UREG32(UD_DMA_SADDR(ch)) = addr;
        UREG32(UD_DMA_DADDR(ch)) = FIFO_ADDR(n);
    } else {
        /* 2026-12-16 in Rockbox, alongside the card's DMA: stock's bursts
         * ended 64 bytes off a packet now and then; single 32-bit
         * transfers never finished (hardware.md "USB") */
        UREG32(UD_DMA_CTL(ch)) = out_ctl;
        UREG32(UD_DMA_SADDR(ch)) = FIFO_ADDR(n);
        UREG32(UD_DMA_DADDR(ch)) = addr;
    }
    UREG32(UD_DMA_LEN(ch)) = len;
    UREG32(UD_DMA_START(ch)) = 1;
}

/* Gives the endpoint back to the interrupt handler, the transfer done or
 * not; a stopped one also leaves auto mode at once (the caller resets the
 * FIFO). */
static void dma_end(unsigned n, bool in, bool stopped)
{
    unsigned ch = in ? DMA_CH_IN : DMA_CH_OUT;

    if (stopped) {
        /* what a stopped transfer left: [111] bytes still to move (24 bits)
         * | start bit << 24 | done bit << 25 | IN << 31; [110] 0xd5 << 24 |
         * the endpoint's status | auto-transfer control << 8 | +0x400 << 16 */
        usb_stat[R_USB_LAST] =
            (UREG32(UD_DMA_CH(ch) + 0x1c) & 0xffffff) |
            (UREG32(UD_DMA_START(ch)) & 1) << 24 |
            ((UREG32(UD_DMA_PEND) >> ch) & 1) << 25 | (uint32_t)in << 31;
        usb_stat[R_USB_ERROR] = 0xd5000000 |
            REG8(in ? INCS(n) : OUTCS(n)) | REG8(in ? AUTO_IN : AUTO_OUT) << 8 |
            REG8(USBEIRQ) << 16;
        if (!in)
            lark_xstats.out_dma_stopped++;
#ifdef TS17_USB_RAMTEST
        eps[n][in].dma_left = usb_stat[R_USB_LAST] & 0xffffff;
#endif
    }
    UREG32(UD_DMA_START(ch)) &= ~1u;
    UREG32(UD_DMA_PEND) = DMA_BITS(ch);
    REG8(USBEIRQ2) |= 4;
    if (stopped)
        REG8(in ? AUTO_IN : AUTO_OUT) = 0x80;
    if (in) {
        if (stopped) {
            REG8(FIFOCTRL) = RST_IN | n;        /* manual commit */
            in_auto = false;
        }
        REG8(IN07IRQ) = 1 << n;
        REG8(IN07IEN) |= 1 << n;
    } else {
        REG8(OUT07IRQ) = 1 << n;
        REG8(OUT07IEN) |= 1 << n;
    }
    eps[n][in].dma = false;
}

/* Before programmed I/O on EP1 IN after DMA: the FIFO back to manual
 * commit once the host has taken what the DMA left there (all buffers
 * free), within ~5 ms */
static void in_manual(unsigned n)
{
    for (int i = 0; i < 500; i++) {
        uint8_t cs = REG8(INCS(n));
        if (!(cs & CS_BUSY) && ((cs >> 2) & 3) == IN_BUFS - 1)
            break;
        if (i == 499)
            usb_stat[R_USB_ERROR] = 0xd7a10000 | cs;   /* went on anyway */
        udelay(10);
    }
    REG8(FIFOCTRL) = RST_IN | n;
    in_auto = false;
}

/* --- transfers ---------------------------------------------------------- */

/* Bulk OUT data (EP2, 1 KiB and more): timing for xferstats-lark.h */
static bool is_out_data(unsigned n, bool in, uint32_t length)
{
    return n == DMA_EP_OUT && !in && length >= 1024;
}

static void out_started(unsigned n, struct ep_state *s)
{
    uint32_t now = lark_xstats_usec();
    uint8_t cs = REG8(OUTCS(n));

    if (out_end_valid && now - out_end_us < 1000000) {
        lark_xstats.out_gaps++;
        lark_xstats.out_gap_us += now - out_end_us;
    }
    out_end_valid = false;
    s->t0 = now;
    if (!(cs & CS_BUSY))                /* auto mode: a packet waits */
        lark_xstats.out_waiting++;
#ifdef TS17_USB_RAMTEST
    s->cs0 = cs;
#endif
}

static void out_finished(struct ep_state *s, int status, bool dma)
{
    uint32_t now = lark_xstats_usec(), us = now - s->t0;

    lark_xstats.out_xfers++;
    lark_xstats.out_kib += s->progress / 1024;
    lark_xstats.out_us += us;
    if (us > lark_xstats.out_max_us)
        lark_xstats.out_max_us = us;
    if (dma)
        lark_xstats.out_dma++;
    if (status)
        lark_xstats.out_fail++;
    out_end_us = now;
    out_end_valid = true;
#ifdef TS17_USB_RAMTEST
    struct rt_xfer x = {
        .buf = s->buf, .len = s->length, .got = s->progress,
        .mode = s->mode, .drained = s->drained, .left = s->dma_left,
        .us = us, .status = status, .cs = s->cs0, .dma = dma,
    };
    usb_ramtest_out_done(&x);
#endif
}

/* Ends a transfer: wakes a blocking caller and tells the core. */
static void complete(unsigned n, bool in, int status)
{
    struct ep_state *s = &eps[n][in];
    if (!s->active)
        return;
    bool dma = s->dma;
    if (dma)
        dma_end(n, in, status != 0);
    if (is_out_data(n, in, s->length))
        out_finished(s, status, dma);
    s->active = false;
    s->status = status;
    if (s->blocking)
        semaphore_release(&s->done);
    usb_stat[status ? R_USB_CANCELS : R_USB_DONE]++;
    usb_core_transfer_complete(n, in ? USB_DIR_IN : USB_DIR_OUT, status,
                               (int)s->progress);
}

/* Drops a transfer without telling the core (bus reset, new SETUP). */
static void discard(unsigned n, bool in)
{
    struct ep_state *s = &eps[n][in];
    if (!s->active)
        return;
    if (s->dma)
        dma_end(n, in, true);
    s->active = false;
    s->status = -1;
    if (s->blocking)
        semaphore_release(&s->done);
    usb_stat[R_USB_CANCELS]++;
}

static void discard_all(void)
{
    for (unsigned n = 0; n < USB_NUM_ENDPOINTS; n++) {
        discard(n, false);
        discard(n, true);
    }
}

static void ep0_in_packet(struct ep_state *s)
{
    uint32_t k = s->length - s->progress;
    if (k > EP0_MPS)
        k = EP0_MPS;
    for (uint32_t i = 0; i < k; i++)
        REG8(EP0IN_BUF + i) = s->buf[s->progress + i];
    s->progress += k;
    if (k == 0)
        s->zlp = false;
    REG8(IN0BC) = k;
}

/* One packet (zero-length if nothing is left) into a free buffer */
static void in_packet(unsigned n, struct ep_state *s)
{
    uint32_t k = s->length - s->progress;
    if (k > s->mps)
        k = s->mps;
    fifo_write(n, s->buf + s->progress, k);
    REG16(INBC(n)) = k;
    REG8(INCS(n)) |= CS_BUSY;
    s->progress += k;
    usb_stat[R_USB_IN_PKTS]++;
}

/* Fills the free IN buffers; the transfer is done once all of it is in the
 * FIFO (the caller's buffer is no longer needed). */
static void in_fill(unsigned n, struct ep_state *s)
{
    while (s->active && !s->dma && !(REG8(INCS(n)) & CS_BUSY)) {
        in_packet(n, s);
        if (s->progress == s->length)
            complete(n, true, 0);
    }
}

/* EP0 OUT takes one packet per arming; bulk OUT endpoints re-arm themselves
 * (auto mode) once armed by out_arm_all() */
static void arm_out(unsigned n)
{
    if (n == 0)
        REG8(OUT0BC) = 0;
}

static void out_arm_all(unsigned n)
{
    for (int i = 0; i < OUT_BUFS; i++)
        REG8(OUTCS(n)) |= CS_BUSY;
}

/* Reads and drops the rest of a packet, so auto mode releases its buffer */
static void fifo_skip(unsigned n, uint32_t k)
{
    while (k--)
        (void)REG8(FIFO(n));
}

/* The status stage of a request with an IN data stage: armed by the core
 * before the data, done once the data is out and EP0CS bit 1 written. */
static void ep0_in_finished(void)
{
    REG8(EP0CS) |= EP0CS_DONE;
    complete(0, true, 0);
    struct ep_state *st = &eps[0][DIR_OUT];
    if (st->active && st->length == 0)
        complete(0, false, 0);
}

static void ep_in_irq(unsigned n)
{
    struct ep_state *s = &eps[n][DIR_IN];
    if (!s->active)
        return;
    if (n == 0) {
        if (REG8(EP0CS) & EP0CS_INBUSY)
            return;
        if (s->progress < s->length || s->zlp)
            ep0_in_packet(s);
        else
            ep0_in_finished();
        return;
    }
    in_fill(n, s);
}

static void ep0_out_irq(void)
{
    struct ep_state *s = &eps[0][DIR_OUT];
    uint32_t count = REG8(OUT0BC), take;
    if (!s->active || s->length == 0) {
        usb_stat[R_USB_STRAY]++;             /* the status stage lands here */
        return;
    }
    take = s->length - s->progress;
    if (take > count)
        take = count;
    for (uint32_t i = 0; i < take; i++)
        s->buf[s->progress + i] = REG8(EP0OUT_BUF + i);
    s->progress += take;
    if (count > take)
        complete(0, false, -1);
    else if (count < EP0_MPS || s->progress == s->length)
        complete(0, false, 0);
    else
        arm_out(0);
}

/* Takes the waiting packets into the transfer until it is done; packets
 * that come with no transfer asking stay in the FIFO for the next one. */
static void out_drain(unsigned n)
{
    struct ep_state *s = &eps[n][DIR_OUT];
    while (s->active && !s->dma && !(REG8(OUTCS(n)) & CS_BUSY)) {
        uint32_t count = REG16(OUTBC(n)), take = s->length - s->progress;
        if (take > count)
            take = count;
        fifo_read(n, s->buf + s->progress, take);
        if (count > take)                       /* overrun: drop the rest */
            fifo_skip(n, count - take);
        s->progress += take;
        usb_stat[R_USB_OUT_PKTS]++;
        if (count > take)
            complete(n, false, -1);
        else if (count < s->mps || s->progress == s->length)
            complete(n, false, 0);
    }
}

#ifdef TS17_USB_RAMTEST
/* RT_DRAIN_FIRST: the whole packets already waiting, taken by the CPU, so
 * the DMA starts on an empty FIFO */
static void out_take_waiting(unsigned n, struct ep_state *s)
{
    while (s->length - s->progress >= s->mps &&
           !(REG8(OUTCS(n)) & CS_BUSY)) {
        uint32_t count = REG16(OUTBC(n));
        if (count != s->mps)
            break;
        fifo_read(n, s->buf + s->progress, count);
        s->progress += count;
        usb_stat[R_USB_OUT_PKTS]++;
    }
    s->drained = s->progress;
}
#endif

static void ep_out_irq(unsigned n)
{
    if (n == 0)
        ep0_out_irq();
    else if (eps[n][DIR_OUT].active)
        out_drain(n);
    else
        usb_stat[R_USB_STRAY]++;             /* kept for the next transfer */
}

static void setup_irq(void)
{
    uint8_t b[8];
    struct usb_ctrlrequest req;

    for (int i = 0; i < 8; i++)
        b[i] = REG8(SETUPDAT + i);
    REG8(USBIRQ) = IRQ_SETUP;
    if (REG8(EP0CS) & EP0CS_STALL)
        REG8(EP0CS) &= ~EP0CS_STALL;
    discard(0, false);
    discard(0, true);
    usb_core_control_cancelled();

    usb_stat[R_USB_SETUPS]++;
    usb_stat[R_USB_SETUP0] = b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24;
    req.bRequestType = b[0];
    req.bRequest = b[1];
    req.wValue = b[2] | b[3] << 8;
    req.wIndex = b[4] | b[5] << 8;
    req.wLength = b[6] | b[7] << 8;
    if (usb_drv_is_set_address(&req)) {
        usb_core_notify_set_address(req.wValue & 0x7f);
        return;
    }
    setup_wlength = req.wLength;
    usb_core_setup_received(&req);
}

void usb_drv_int(void)
{
    uint8_t irq, in, out;

    if (!ready)
        return;
    usb_stat[R_USB_IRQS]++;
    /* the line to the CPU: written back with its pending bit (stock ISR) */
    uint8_t e = REG8(USBEIRQ);
    if (REG8(USBEIRQ2) & 4)
        REG8(USBEIRQ2) |= 4;                    /* DMA's flag, as the ROM */
    for (int i = 0; i < 8 && (REG8(USBEIRQ) & EIRQ_PENDING); i++)
        REG8(USBEIRQ) = (e & 0x0f) | EIRQ_PENDING;
    if (REG8(OTGIRQ))
        REG8(OTGIRQ) = REG8(OTGIRQ);

    irq = REG8(USBIRQ) & REG8(USBIEN);
    if (irq & IRQ_RESET) {
        REG8(USBIRQ) = IRQ_RESET;
        usb_stat[R_USB_RESETS]++;
        usb_stat[R_USB_SPEED] = REG8(USBCS);
        discard_all();
        for (unsigned n = 1; n < USB_NUM_ENDPOINTS; n++)
            eps[n][DIR_IN].mps = eps[n][DIR_OUT].mps = 0;
        usb_core_bus_reset();
    }
    if (irq & IRQ_HS) {
        REG8(USBIRQ) = IRQ_HS;
        usb_stat[R_USB_SPEED] = REG8(USBCS);
    }
    if (irq & IRQ_SUSPEND)
        REG8(USBIRQ) = IRQ_SUSPEND;
    if (irq & IRQ_SETUP)
        setup_irq();

    in = REG8(IN07IRQ) & REG8(IN07IEN);
    out = REG8(OUT07IRQ) & REG8(OUT07IEN);
    for (unsigned n = 0; n < USB_NUM_ENDPOINTS; n++) {
        if (out & (1 << n)) {
            REG8(OUT07IRQ) = 1 << n;
            ep_out_irq(n);
        }
        if (in & (1 << n)) {
            REG8(IN07IRQ) = 1 << n;
            ep_in_irq(n);
        }
    }
    report_state();
}

/* Called from the vector table (crt0-lark.S) */
void usb_irq_handler(void)
{
    usb_drv_int();
}

/* DMA done: the whole transfer is in memory (OUT) or in the FIFO (IN) */
static void dma_done(unsigned n, bool in)
{
    unsigned ch = in ? DMA_CH_IN : DMA_CH_OUT;
    struct ep_state *s = &eps[n][in];

    UREG32(UD_DMA_PEND) = DMA_BITS(ch);
    if (!s->active || !s->dma)
        return;
#ifdef TS17_USB_RAMTEST
    s->dma_left = UREG32(UD_DMA_CH(ch) + 0x1c) & 0xffffff;
    if (!in && (s->mode & RT_UNCACHED))
        discard_dcache_range(s->dma_buf, s->dma_len);
#endif
    s->progress = s->length;
    usb_stat[R_USB_DMA] += in ? 1 : 0x10000;
    complete(n, in, 0);
    report_state();
}

void dma5_irq_handler(void)
{
    dma_done(DMA_EP_IN, true);
}

void dma6_irq_handler(void)
{
    dma_done(DMA_EP_OUT, false);
}

static int start(int endpoint, void *ptr, int length, bool in, bool blocking)
{
    unsigned n = EP_NUM(endpoint);
    struct ep_state *s;
    int irq;

    if (n >= USB_NUM_ENDPOINTS || length < 0 || (length && !ptr))
        return -1;
    s = &eps[n][in];
    irq = disable_irq_save();
    if (!ready || s->active || (n && !s->mps)) {
        restore_irq(irq);
        usb_stat[R_USB_ERROR] = 0xbad0000 | n << 8 | in;
        return -1;
    }
    s->buf = ptr;
    s->length = length;
    s->progress = 0;
    s->status = 0;
    s->blocking = blocking;
    s->zlp = false;
    s->dma = n && dma_usable(n, in, ptr, length);
#ifdef TS17_USB_RAMTEST
    s->mode = usb_ramtest_mode;
    s->drained = 0;
    s->dma_left = 0;
#endif
    s->active = true;
    if (blocking)
        semaphore_wait(&s->done, 0);            /* drain an old signal */
    if (is_out_data(n, in, length))
        out_started(n, s);
#ifdef TS17_USB_RAMTEST
    if (s->dma && !in && (s->mode & RT_DRAIN_FIRST)) {
        out_take_waiting(n, s);
        if (s->length - s->progress < 1024)
            s->dma = false;                     /* the rest by the CPU */
    }
#endif

    if (n == 0 && in) {
        if (length == 0) {
            /* the status stage of a request without IN data */
            REG8(EP0CS) |= EP0CS_DONE;
            complete(0, true, 0);
        } else {
            s->zlp = length < setup_wlength && !(length % EP0_MPS);
            ep0_in_packet(s);
        }
    } else if (n == 0) {
        if (length)
            arm_out(0);
        /* length 0: the status of an IN request, ended in ep0_in_finished */
    } else if (s->dma) {
        if (in) {
            REG8(IN07IEN) &= ~(1 << n);         /* the DMA fills the FIFO */
            if (!in_auto) {
                REG8(FIFOCTRL) = 0x20 | RST_IN | n;
                in_auto = true;
            }
        } else {
            REG8(OUT07IEN) &= ~(1 << n);        /* the DMA empties it */
        }
#ifdef TS17_USB_RAMTEST
        dma_go(n, in, s->buf + s->progress, s->length - s->progress, s->mode);
#else
        dma_go(n, in, ptr, length, 0);
#endif
    } else if (in) {
        if (in_auto && n == DMA_EP_IN)
            in_manual(n);
        in_fill(n, s);      /* all buffers full: the IN interrupt goes on */
    } else {
        if (s->progress < s->length)
            out_drain(n);       /* packets that came before we asked */
        else
            complete(n, false, 0);  /* nothing asked, or all taken already */
    }
    restore_irq(irq);

    if (!blocking)
        return 0;
    if (semaphore_wait(&s->done, TRANSFER_TIMEOUT) == OBJ_WAIT_TIMEDOUT) {
        usb_drv_reset_endpoint(endpoint, in);
        return -1;
    }
    return s->status;
}

int usb_drv_send(int endpoint, void *ptr, int length)
{
    return start(endpoint, ptr, length, true, true);
}

int usb_drv_send_nonblocking(int endpoint, void *ptr, int length)
{
    return start(endpoint, ptr, length, true, false);
}

int usb_drv_recv_blocking(int endpoint, void *ptr, int length)
{
    return start(endpoint, ptr, length, false, true);
}

int usb_drv_recv_nonblocking(int endpoint, void *ptr, int length)
{
    return start(endpoint, ptr, length, false, false);
}

/* EP0 transfers are dropped silently: the core keeps its own control state
 * and treats an unexpected EP0 completion as fatal. */
void usb_drv_cancel_all_transfers(void)
{
    int irq = disable_irq_save();
    discard(0, false);
    discard(0, true);
    for (unsigned n = 1; n < USB_NUM_ENDPOINTS; n++)
        for (int d = 0; d < 2; d++)
            complete(n, d, -1);
    restore_irq(irq);
}

void usb_drv_reset_endpoint(int endpoint, bool send)
{
    unsigned n = EP_NUM(endpoint);
    if (n >= USB_NUM_ENDPOINTS)
        return;
    int irq = disable_irq_save();
    if (n == 0) {
        discard(0, send);
    } else {
        complete(n, send, -1);
        if (ready) {
            ep_reset(send ? (RST_IN | n) : n, RST_FIFO);
            if (!send && eps[n][DIR_OUT].mps)
                out_arm_all(n);         /* GUESS: a FIFO reset disarms */
        }
    }
    restore_irq(irq);
}

/* --- endpoints ---------------------------------------------------------- */

void usb_drv_ep_init(const struct usb_drv_ep_alloc_ctx *ctx, int endpoint)
{
    unsigned n = EP_NUM(endpoint);
    bool in = EP_DIR(endpoint) == DIR_IN;
    int type = ctx->type[n][in], mps = ctx->max_packet_size[n][in];
    int irq;

    if (n == 0 || n >= USB_NUM_ENDPOINTS || !ready)
        return;
    if (mps <= 0 || mps > 512)
        mps = (REG8(USBCS) & CS_HIGHSPEED) ? 512 : 64;
    irq = disable_irq_save();
    if (in) {
        REG16(INMPS(n)) = mps;
        REG32(INSTART(n)) = fifo_in[n];
        REG8(INCON(n)) = (type & 3) << 2 | (IN_BUFS - 1);
        REG8(FIFOCTRL) = RST_IN | n;            /* manual commit */
        if (n == DMA_EP_IN)
            in_auto = false;
        ep_reset(RST_IN | n, RST_FIFO | RST_TOGGLE);
        REG8(INCON(n)) |= CON_EN;
        REG8(IN07IRQ) = 1 << n;
        REG8(IN07IEN) |= 1 << n;
    } else {
        REG16(OUTMPS(n)) = mps;
        REG32(OUTSTART(n)) = fifo_out[n];
        REG8(OUTCON(n)) = (type & 3) << 2 | (OUT_BUFS - 1);
        REG8(FIFOCTRL) = n | 0x20;              /* auto */
        if (n == DMA_EP_OUT) {
            REG8(AUTO_OUT) = 0x80;              /* the ROM's one reset */
            REG8(AUTO_OUT) = 0;
        }
        ep_reset(n, RST_FIFO | RST_TOGGLE);
        REG8(OUTCON(n)) |= CON_EN;
        out_arm_all(n);
        REG8(OUT07IRQ) = 1 << n;
        REG8(OUT07IEN) |= 1 << n;
    }
    eps[n][in].mps = mps;
    report_state();
    restore_irq(irq);
}

void usb_drv_ep_deinit(const struct usb_drv_ep_alloc_ctx *ctx, int endpoint)
{
    unsigned n = EP_NUM(endpoint);
    bool in = EP_DIR(endpoint) == DIR_IN;
    (void)ctx;

    if (n == 0 || n >= USB_NUM_ENDPOINTS)
        return;
    usb_drv_reset_endpoint(endpoint, in);
    int irq = disable_irq_save();
    if (ready) {
        if (in) {
            REG8(IN07IEN) &= ~(1 << n);
            REG8(INCON(n)) = 0;
        } else {
            REG8(OUT07IEN) &= ~(1 << n);
            REG8(OUTCON(n)) = 0;
        }
    }
    eps[n][in].mps = 0;
    restore_irq(irq);
}

bool usb_drv_stalled(int endpoint, bool in)
{
    unsigned n = EP_NUM(endpoint);
    if (!ready || n >= USB_NUM_ENDPOINTS)
        return false;
    if (n == 0)
        return REG8(EP0CS) & EP0CS_STALL;
    return REG8(in ? INCON(n) : OUTCON(n)) & CON_STALL;
}

void usb_drv_stall(int endpoint, bool stall, bool in)
{
    unsigned n = EP_NUM(endpoint);
    int irq;

    if (!ready || n >= USB_NUM_ENDPOINTS)
        return;
    irq = disable_irq_save();
    if (n == 0) {
        if (stall) {
            discard(0, false);
            discard(0, true);
            REG8(EP0CS) |= EP0CS_STALL;
            usb_stat[R_USB_STALLS]++;
        } else {
            REG8(EP0CS) &= ~EP0CS_STALL;
        }
    } else {
        uint8_t sel = in ? (RST_IN | n) : n;
        unsigned con = in ? INCON(n) : OUTCON(n);
        if (stall) {
            complete(n, in, -1);
            REG8(con) |= CON_STALL;
            ep_reset(sel, RST_FIFO);
            if (!in)
                out_arm_all(n);         /* GUESS: a FIFO reset disarms */
            usb_stat[R_USB_STALLS]++;
        } else {
            REG8(con) &= ~CON_STALL;
            ep_reset(sel, RST_TOGGLE);
        }
    }
    restore_irq(irq);
}

/* --- start and stop ----------------------------------------------------- */

void usb_drv_startup(void)
{
    for (unsigned n = 0; n < USB_NUM_ENDPOINTS; n++) {
        usb_drv_ep_specs[n].type[DIR_IN] = USB_ENDPOINT_TYPE_NONE;
        usb_drv_ep_specs[n].type[DIR_OUT] = USB_ENDPOINT_TYPE_NONE;
        semaphore_init(&eps[n][DIR_IN].done, 1, 0);
        semaphore_init(&eps[n][DIR_OUT].done, 1, 0);
    }
    usb_drv_ep_specs[0].type[DIR_IN] = USB_ENDPOINT_XFER_CONTROL;
    usb_drv_ep_specs[0].type[DIR_OUT] = USB_ENDPOINT_XFER_CONTROL;
    usb_drv_ep_specs[DMA_EP_IN].type[DIR_IN] = USB_ENDPOINT_XFER_BULK;
    usb_drv_ep_specs[DMA_EP_OUT].type[DIR_OUT] = USB_ENDPOINT_XFER_BULK;
    for (int i = R_USB; i <= R_USB_LAST; i++)
        usb_stat[i] = 0;
    report_state();
}

void usb_drv_init(void)
{
    if (ready)
        return;
    usb_stat[R_USB_INITS]++;
    usb_drv_int_enable(false);
    controller_on();
    for (unsigned n = 0; n < USB_NUM_ENDPOINTS; n++)
        eps[n][DIR_IN].mps = eps[n][DIR_OUT].mps = 0;
    REG8(USBIRQ) = 0xff;
    REG8(IN07IRQ) = 0xff;
    REG8(OUT07IRQ) = 0xff;
    REG8(IN07IEN) = 1;                          /* EP0 */
    REG8(OUT07IEN) = 1;
    REG8(USBIEN) = IRQ_SETUP | IRQ_RESET | IRQ_HS;
    REG8(USBEIRQ) |= EIRQ_ENABLE;
    in_auto = false;
    int irq = disable_irq_save();               /* shared with audio's bits */
    UREG32(UD_DMA_PEND) = DMA_BITS(DMA_CH_IN) | DMA_BITS(DMA_CH_OUT);
    UREG32(UD_DMA_IE) |= 1u << DMA_CH_IN | 1u << DMA_CH_OUT;    /* done */
    restore_irq(irq);
    ready = true;
    report_state();
    usb_drv_int_enable(true);
    usb_attach();       /* USB_DETECT_BY_REQUEST: the host's requests decide */
}

void usb_drv_exit(void)
{
    if (!ready)
        return;
    usb_drv_int_enable(false);
    REG8(USBCS) |= CS_DISCONNECT;
    int irq = disable_irq_save();
    discard_all();                              /* stops any DMA */
    UREG32(UD_DMA_IE) &= ~(1u << DMA_CH_IN | 1u << DMA_CH_OUT);
    restore_irq(irq);
    for (unsigned n = 0; n < USB_NUM_ENDPOINTS; n++)
        eps[n][DIR_IN].mps = eps[n][DIR_OUT].mps = 0;
    controller_off();
    ready = false;
    report_state();
}

void usb_attach(void)
{
    if (ready) {
        REG8(USBCS) &= ~CS_DISCONNECT;
        report_state();
    }
}

bool usb_drv_powered(void)
{
    return UREG32(UD_PMU_DET) & UD_PMU_DET_DC5V;
}

bool usb_drv_connected(void)
{
    return ready && !(REG8(USBCS) & CS_DISCONNECT);
}

int usb_drv_port_speed(void)
{
    return ready && (REG8(USBCS) & CS_HIGHSPEED) ? 1 : 0;
}

void usb_drv_set_test_mode(int mode)
{
    (void)mode;
}
