/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Lark on-chip DAC: clocks, reference, output stage power-up and sample rate.
 * pcm-lark.c feeds it. Register facts: lark.h.
 * The analog control words' bits are not named; the values below are the
 * hardware's power-up configuration.
 *
 * NOT FROM A DATASHEET: the registers, values and order come from the Lark
 * clean room's facts (L-F-0001 to L-F-0011, L-F-0035) and from measurement
 * on the players, as lark.h's do.
 */
#include "config.h"
#include "system.h"
#include "kernel.h"
#include "audiohw.h"
#include "pcm_sw_volume.h"
#include "gpio-lark.h"
#include "dac-lark.h"
#include "devlog.h"

/* The audio reference, LARK_REF_LDO_CTL, at its running value: on (bit 0),
 * bits 3:2 = 3, 9:6 = 0xf, 11:10 = 1 (not decoded), bit 19 clear. No charge
 * time is known to be needed before the outputs connect. */
#define REF_FIELDS          0x80fcfu
#define REF_RUN             0x007cdu

/* The output stage connected and idle, both channels: the board's values
 * (LARK_DAC_A0_CONNECTED, LARK_DAC_A1_CONNECTED in its config). ANALOG1 bits
 * 16 and 17 connect left and right; ANALOG0's bits are not decoded beyond
 * LARK_DAC_A0_MUTE. ANALOG2 keeps its reset value. */
#define A0_CONNECTED        LARK_DAC_A0_CONNECTED
#define A1_CONNECTED        LARK_DAC_A1_CONNECTED

static unsigned long dac_rate = 44100;  /* the built-in sink's */

static void audio_pll_set(unsigned long rate)
{
    uint32_t pll = rate % 11025 ? LARK_AUDIO_PLL_48 : LARK_AUDIO_PLL_44;
    LARK_AUDIO_PLL0 = (LARK_AUDIO_PLL0 & ~LARK_AUDIO_PLL_MASK) | pll;
}

/* The built-in sink keeps its configured rate while another sink plays
 * (Bluetooth), and nothing then sets the PLL for the ADC: a recording after
 * 48 kHz playback ran at 48 kHz, counted as 44.1 (26 s in 23.9) */
void lark_audio_pll_capture(bool on)
{
    audio_pll_set(on ? 44100 : dac_rate);
}

void lark_dac_set_rate(unsigned long rate)
{
    dac_rate = rate;
    audio_pll_set(rate);
    /* both rates: the audio PLL / 4, digital path rate setting 2 */
    LARK_CLK_DAC = (LARK_CLK_DAC & ~LARK_CLK_DAC_DIV_MASK) | LARK_CLK_DAC_DIV_OSR2;
    LARK_DAC_DIGCTL = (LARK_DAC_DIGCTL & ~LARK_DAC_DIGCTL_CFG_MASK) |
                      LARK_DAC_DIGCTL_OSR2 | LARK_DAC_DIGCTL_RUN;
}

void lark_dac_init(void)
{
    lark_module_start(LARK_MODULE_DAC);
    lark_module_start(LARK_MODULE_ADC);     /* holds the reference */
#ifndef LARK_DAC_ANTIPOP    /* else it comes up, charged, at power-up */
    LARK_REF_LDO_CTL = (LARK_REF_LDO_CTL & ~REF_FIELDS) | REF_RUN;
#endif
    lark_dac_set_rate(44100);
    /* PCM buffer thresholds */
    LARK_DAC_PCMCTL = (LARK_DAC_PCMCTL & ~LARK_DAC_PCMCTL_CFG_MASK) |
                      LARK_DAC_PCMCTL_CFG;
    LARK_DAC_THR_HE = LARK_DAC_THR_HE_INIT;
    LARK_DAC_THR_HF = LARK_DAC_THR_HF_INIT;
    LARK_DAC_PCMSTAT |= LARK_DAC_PCMSTAT_INIT;
    LARK_DAC_VOL_L &= ~LARK_DAC_VOL_FADE;
    LARK_DAC_VOL_R &= ~LARK_DAC_VOL_FADE;
}

/* Volume in the DAC's own level (pcm-lark.c's sink takes no software
 * volume), in centibels; the lowest setting mutes the output stage (from
 * stock firmware). They are kept here and applied once the output stage
 * is up. */
static int volume_l = LARK_VOLUME_DEFAULT, volume_r = LARK_VOLUME_DEFAULT;
static bool powered;

static uint32_t dac_level(int cb)
{
    int level = LARK_DAC_VOL_0DB + (cb * 4 - 7) / 15;  /* 3.75 cB steps */
    return MAX(1, MIN(level, (int)LARK_DAC_VOL_0DB));
}

static void apply_volume(void)
{
    LARK_DAC_VOL_L = (LARK_DAC_VOL_L & ~LARK_DAC_VOL_LEVEL) | dac_level(volume_l);
    LARK_DAC_VOL_R = (LARK_DAC_VOL_R & ~LARK_DAC_VOL_LEVEL) | dac_level(volume_r);
    if (volume_l <= LARK_VOLUME_MIN && volume_r <= LARK_VOLUME_MIN)
        LARK_DAC_ANALOG0 |= LARK_DAC_A0_MUTE;
    else
        LARK_DAC_ANALOG0 &= ~LARK_DAC_A0_MUTE;
}

#ifdef LARK_DAC_ANTIPOP
/* The owner's own port's power-up (k1-k8, quiet on a TS17's headphones;
 * k9's plain one below made seconds of noise at boot): the reference's
 * capacitor fast-charged, then the output stage's parts switched on in a
 * fixed order around two slow ramps of the output at 48 kHz. The values
 * and order are those that port measured to work; the bits are not
 * decoded. A stalled FIFO ends it early (antipop_failed) and the plain
 * power-up still follows. */
#define ANTIPOP_SPINS 200000            /* ~10 ms of polling */

static bool antipop_failed;

static void antipop_put(uint32_t l, uint32_t r)  /* one frame, when there is room */
{
    for (int i = 0; !antipop_failed; i++) {
        if ((LARK_DAC_PCMSTAT & 0xffe) && (LARK_DAC_STAT & 0x3e)) {
            LARK_DAC_FIFO0 = l;
            LARK_DAC_FIFO0 = r;
            return;
        }
        if (i > ANTIPOP_SPINS)
            antipop_failed = true;
    }
}

static void antipop_push(uint32_t v, int n)      /* without a room check */
{
    while (n--)
        LARK_DAC_FIFO0 = v;
}

static void antipop_wait_empty(void)
{
    for (int i = 0; !antipop_failed && (LARK_DAC_PCMSTAT & 0xfff) != 0x800; i++)
        if (i > 40 * ANTIPOP_SPINS)
            antipop_failed = true;
}

/* VOL_L/R settle on 0 dB, acknowledging "level reached" */
static void antipop_vol_0db(volatile unsigned long *reg)
{
    for (int i = 0; *reg & LARK_DAC_VOL_DONE; i++) {
        *reg |= LARK_DAC_VOL_DONE;
        if (i > ANTIPOP_SPINS)
            return;
    }
    if ((*reg & LARK_DAC_VOL_LEVEL) != LARK_DAC_VOL_0DB) {
        *reg = (*reg & ~LARK_DAC_VOL_LEVEL) | LARK_DAC_VOL_0DB;
        for (int i = 0; !(*reg & LARK_DAC_VOL_DONE) && i < ANTIPOP_SPINS; i++)
            ;
        *reg |= LARK_DAC_VOL_DONE;
    }
}

static void antipop_vref_on(void)
{
    uint32_t v = LARK_REF_LDO_CTL;
    LARK_REF_LDO_CTL = (v & 0xfff3fff3u) | 0x803c0u;
    LARK_REF_LDO_CTL |= 1;
    if (!(v & 1)) {                     /* was off: fast-charge it */
        LARK_REF_LDO_CTL |= 2;
        udelay(10000);
        LARK_REF_LDO_CTL &= ~2u;
    }
    udelay(1000);
    LARK_REF_LDO_CTL = (LARK_REF_LDO_CTL & 0xfff3fff3u) | 0xc;
}

static void antipop_on(void)
{
    uint32_t keep, v;

    audio_pll_set(48000);
    LARK_CLK_DAC = (LARK_CLK_DAC & ~LARK_CLK_DAC_DIV_MASK) | LARK_CLK_DAC_DIV_OSR2;
    antipop_vref_on();
    keep = LARK_DAC_FIFOCTL;
    LARK_DAC_DIGCTL = (LARK_DAC_DIGCTL & ~LARK_DAC_DIGCTL_CFG_MASK) |
                      LARK_DAC_DIGCTL_OSR2 | LARK_DAC_DIGCTL_RUN;
    LARK_DAC_VOL_L &= ~LARK_DAC_VOL_FADE;
    LARK_DAC_VOL_R &= ~LARK_DAC_VOL_FADE;
    LARK_DAC_ANALOG0 &= ~0x08000000u;
    LARK_DAC_ANALOG0 &= ~0x06000000u;
    LARK_CLK_DAC |= LARK_CLK_DAC_FIFO;
    LARK_DAC_DIGCTL |= LARK_DAC_DIGCTL_FIFO0;
    LARK_DAC_DIGCTL &= ~LARK_DAC_DIGCTL_FIFO1;
    LARK_DAC_ANALOG0 |= 0x10000;
    LARK_DAC_ANALOG0 |= 1;
    LARK_DAC_ANALOG1 &= ~0x30000u;
    LARK_DAC_ANALOG1 &= ~0x40000u;
    LARK_DAC_ANALOG0 |= 0x4000;
    LARK_DAC_ANALOG0 |= 6;
    LARK_DAC_ANALOG0 |= 0x140;
    LARK_DAC_ANALOG0 |= 0x1400;
    LARK_DAC_ANALOG0 |= 0x2200;
    LARK_DAC_ANALOG0 |= 0x140000;
    LARK_DAC_ANALOG0 |= 0xe00000;
    antipop_vol_0db(&LARK_DAC_VOL_L);
    antipop_vol_0db(&LARK_DAC_VOL_R);

    LARK_DAC_FIFOCTL = 0x7301;          /* FIFO0 on, fed by the CPU */
    LARK_DAC_ANALOG1 |= 0x400000;
    LARK_DAC_ANALOG1 |= 0x800000;
    antipop_push(0x7fffff00, 8);
    udelay(2000);
    LARK_DAC_ANALOG1 |= 5;
    LARK_DAC_ANALOG1 |= 0x5000;
    antipop_push(0x7fffff00, 8);
    udelay(2000);
    LARK_DAC_ANALOG1 |= 0x28;
    LARK_DAC_ANALOG1 |= 0x140;

    v = 0;                              /* 0 to negative full scale */
    do {
        antipop_put(v, v);
        v -= 0x1f4000;
    } while (v != 0x7ff2c000 && !antipop_failed);
    antipop_wait_empty();
    antipop_push(0x80000100, 4);
    udelay(2000);
    LARK_DAC_ANALOG0 |= 0xa0000;
    LARK_DAC_ANALOG0 |= 0x880;
    LARK_DAC_ANALOG1 &= ~0x5000u;

    v = 0;                              /* 0 to positive full scale */
    do {
        antipop_put(v, v);
        v += 0xfa000;
    } while (v != 0x800d4000 && !antipop_failed);
    antipop_wait_empty();
    antipop_push(0x7fffff00, 4);
    udelay(2000);
    LARK_DAC_ANALOG1 &= ~5u;
    LARK_DAC_ANALOG1 &= ~0x5000u;
    LARK_DAC_ANALOG1 &= ~0x140u;
    LARK_DAC_ANALOG1 &= ~0x28u;
    LARK_DAC_ANALOG1 &= ~0x400000u;
    LARK_DAC_ANALOG1 &= ~0x800000u;
    antipop_push(0, 4);
    udelay(2000);
    LARK_DAC_FIFOCTL = keep;
    LARK_DAC_ANALOG0 |= 0x20;
    LARK_DAC_ANALOG0 &= ~0x400000u;
    udelay(2000);
    LARK_DAC_ANALOG0 &= ~0x20u;

    /* back to this driver's own settings */
    LARK_REF_LDO_CTL = (LARK_REF_LDO_CTL & ~REF_FIELDS) | REF_RUN;
    lark_dac_set_rate(dac_rate);
    dev_log("dac: anti-pop %s", antipop_failed ? "stalled" : "done");
}
#endif /* LARK_DAC_ANTIPOP */

/* Output stage power-up: the analog supply's bit 4 cleared (no sound with
 * it set), FIFO0 clocked and feeding the digital path, and the stage put
 * straight into its connected state. A cold power-up thumps (about -11 dBFS
 * peak at Line In, settling over seconds; stock's boot measures the same).
 * Connecting at power-up rather than at the first stream keeps a 3.4 kHz
 * idle tone off the output (measured). */
void lark_dac_power_up(void)
{
    LARK_AVDDLDO_CTL &= ~LARK_AVDDLDO_BIT4;
#ifdef LARK_DAC_ANTIPOP
    static bool antipop_ran = false;    /* once, from cold */
    if (!antipop_ran) {
        antipop_ran = true;
        antipop_on();
    }
#endif
    LARK_CLK_DAC |= LARK_CLK_DAC_FIFO;
    LARK_DAC_DIGCTL = (LARK_DAC_DIGCTL | LARK_DAC_DIGCTL_FIFO0) &
                      ~LARK_DAC_DIGCTL_FIFO1;
    LARK_DAC_ANALOG0 = A0_CONNECTED;
    LARK_DAC_ANALOG1 = A1_CONNECTED;
    powered = true;
    apply_volume();
    dev_log("dac: powered up");
}

void lark_dac_dma_mode(void)
{
    LARK_DAC_FIFOCTL = (LARK_DAC_FIFOCTL & ~LARK_DAC_FIFO0_MASK) |
                       LARK_DAC_FIFO0_DMA16;
}

void audiohw_set_volume(int vol_l, int vol_r)
{
    volume_l = vol_l;
    volume_r = vol_r;
    if (powered)
        apply_volume();
    /* the Bluetooth sink's software volume */
    pcm_set_master_volume(vol_l <= LARK_VOLUME_MIN ? PCM_MUTE_LEVEL : vol_l,
                          vol_r <= LARK_VOLUME_MIN ? PCM_MUTE_LEVEL : vol_r);
}

/* Power-off: mute the output stage */
void audiohw_close(void)
{
    powered = false;
    LARK_DAC_ANALOG0 |= LARK_DAC_A0_MUTE;
}

#ifdef HAVE_SPEAKER
/* The speaker's amplifier is on only while the DAC plays, as the setting
 * allows: idle it hisses and draws power. A second's grace after a stop
 * keeps track skips and key beeps from switching it each time. */
static bool speaker_enabled, dac_playing;
static struct timeout amp_off_tmo;

static int amp_off_cb(struct timeout *tmo)
{
    (void)tmo;
    if (!dac_playing)
        lark_speaker_amp(false);
    return 0;
}

void lark_dac_playing(bool playing)
{
    int old = disable_irq_save();
    dac_playing = playing;
    if (playing) {
        timeout_cancel(&amp_off_tmo);
        if (speaker_enabled)
            lark_speaker_amp(true);
    } else if (speaker_enabled) {
        timeout_register(&amp_off_tmo, amp_off_cb, HZ, 0);
    }
    restore_irq(old);
}

/* The speaker setting (audio_enable_speaker: "auto" is off while
 * headphones_inserted()) */
void audiohw_enable_speaker(bool on)
{
    int old = disable_irq_save();
    speaker_enabled = on;
    if (!on)
        timeout_cancel(&amp_off_tmo);
    lark_speaker_amp(on && dac_playing);
    restore_irq(old);
}
#endif /* HAVE_SPEAKER */
