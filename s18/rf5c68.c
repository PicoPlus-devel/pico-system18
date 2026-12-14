/*
 * The Ricoh RF5C68 PCM controller of Sega System 18, after MAME's
 * devices/sound/rf5c68.cpp (license BSD-3-Clause, copyright-holders Olivier
 * Galibert, Aaron Giles).
 *
 * Eight channels play 8-bit sign-magnitude samples (bit 7 set: positive)
 * from 64 KB of wave memory, each from its start (a page of 256 bytes) at
 * its own step (5.11 bytes per sample) to a 0xff, which sends it to its
 * loop start; a channel looping onto a 0xff stops there. The chip makes a
 * sample every 384 clocks; this renders at the output's rate instead, the
 * steps scaled (each channel's address keeps 16 fraction bits), which
 * plays the same bytes at the same times. MAME's output: the sum of the
 * channels, each sample times envelope times pan (a nibble per side) / 32,
 * cut to the chip's 10 bits and clamped to 16.
 */
#include <string.h>

#include "rf5c68.h"
#include "s18_port.h"

static void set_inc(rf5c68_t *c, rf5c68_chan_t *ch)
{
    /* 5.11 bytes per chip sample -> 16.16 bytes per output sample */
    ch->inc = (uint32_t)((double)ch->step * 32.0 * c->ratio + 0.5);
}

void rf5c68_init(rf5c68_t *c, uint32_t clock, double rate, uint8_t *ram)
{
    memset(c, 0, sizeof(*c));
    c->ram = ram;
    c->ratio = ((double)clock / 384.0) / rate;
}

void rf5c68_reset(rf5c68_t *c)
{
    uint8_t *ram = c->ram;
    const double ratio = c->ratio;
    memset(c, 0, sizeof(*c));
    c->ram = ram;
    c->ratio = ratio;
}

void rf5c68_write(rf5c68_t *c, unsigned offset, uint8_t data)
{
    rf5c68_chan_t *ch = &c->chan[c->cbank];
    switch (offset)
    {
    case 0x00: /* envelope */
        ch->env = data;
        break;
    case 0x01: /* pan */
        ch->pan = data;
        break;
    case 0x02: /* FDL */
        ch->step = (uint16_t)((ch->step & 0xff00) | data);
        set_inc(c, ch);
        break;
    case 0x03: /* FDH */
        ch->step = (uint16_t)((ch->step & 0x00ff) | (data << 8));
        set_inc(c, ch);
        break;
    case 0x04: /* LSL */
        ch->loopst = (uint16_t)((ch->loopst & 0xff00) | data);
        break;
    case 0x05: /* LSH */
        ch->loopst = (uint16_t)((ch->loopst & 0x00ff) | (data << 8));
        break;
    case 0x06: /* ST */
        ch->start = data;
        if (!ch->enable)
            ch->addr = (uint32_t)ch->start << 24;
        break;
    case 0x07: /* control */
        c->enable = (data >> 7) & 1;
        if (data & 0x40)
            c->cbank = data & 7;
        else
            c->wbank = (uint16_t)((data & 0xf) << 12);
        break;
    case 0x08: /* channel on/off */
        for (int i = 0; i < 8; i++)
        {
            c->chan[i].enable = (~data >> i) & 1;
            if (!c->chan[i].enable)
                c->chan[i].addr = (uint32_t)c->chan[i].start << 24;
        }
        break;
    }
}

void S18_HOT(rf5c68_render)(rf5c68_t *c, int32_t *l, int32_t *r, int n)
{
    if (!c->enable)
        return;
    int32_t ml[64], mr[64];
    while (n > 0)
    {
        const int k = n > 64 ? 64 : n;
        memset(ml, 0, sizeof(ml));
        memset(mr, 0, sizeof(mr));
        for (int ci = 0; ci < 8; ci++)
        {
            rf5c68_chan_t *ch = &c->chan[ci];
            if (!ch->enable)
                continue;
            const int lv = (ch->pan & 0x0f) * ch->env;
            const int rv = ((ch->pan >> 4) & 0x0f) * ch->env;
            uint32_t addr = ch->addr;
            for (int j = 0; j < k; j++)
            {
                int sample = c->ram[addr >> 16];
                if (sample == 0xff)
                {
                    addr = (uint32_t)ch->loopst << 16;
                    sample = c->ram[addr >> 16];
                    /* a loop onto a loop point: the channel is stuck */
                    if (sample == 0xff)
                        break;
                }
                addr += ch->inc;
                if (sample & 0x80)
                {
                    sample &= 0x7f;
                    ml[j] += (sample * lv) >> 5;
                    mr[j] += (sample * rv) >> 5;
                }
                else
                {
                    ml[j] -= (sample * lv) >> 5;
                    mr[j] -= (sample * rv) >> 5;
                }
            }
            ch->addr = addr;
        }
        /* the chip's 10 bits, clamped */
        for (int j = 0; j < k; j++)
        {
            int32_t a = ml[j] & ~63, b = mr[j] & ~63;
            a = a > 32767 ? 32767 : a < -32768 ? -32768 : a;
            b = b > 32767 ? 32767 : b < -32768 ? -32768 : b;
            l[j] += a;
            r[j] += b;
        }
        l += k;
        r += k;
        n -= k;
    }
}
