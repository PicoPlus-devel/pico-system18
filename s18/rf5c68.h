/*
 * The Ricoh RF5C68 PCM of Sega System 18, after MAME's sound/rf5c68.cpp
 * (license BSD-3-Clause, copyright-holders Olivier Galibert, Aaron Giles);
 * see rf5c68.c.
 */
#ifndef RF5C68_H
#define RF5C68_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint8_t enable, env, pan, start;
    uint32_t addr; /* the byte address in 16.16 (MAME: 16.11) */
    uint16_t step; /* the register: bytes per chip sample in 5.11 */
    uint16_t loopst;
    uint32_t inc; /* step as bytes per output sample, 16.16 */
} rf5c68_chan_t;

typedef struct
{
    rf5c68_chan_t chan[8];
    uint8_t cbank;
    uint16_t wbank;
    uint8_t enable;
    uint8_t *ram; /* 64 KB of wave memory, the caller's */
    double ratio; /* chip samples per output sample */
} rf5c68_t;

/* clock: the chip's (a sample every 384); rate: the output's samples a
 * second; ram: 64 KB */
void rf5c68_init(rf5c68_t *c, uint32_t clock, double rate, uint8_t *ram);
void rf5c68_reset(rf5c68_t *c);
/* a register (offset 0-8) */
void rf5c68_write(rf5c68_t *c, unsigned offset, uint8_t data);
/* the wave memory through its 4 KB window (offset 0-0xfff) */
static inline uint8_t rf5c68_mem_read(const rf5c68_t *c, unsigned offset)
{
    return c->ram[c->wbank | (offset & 0xfff)];
}
static inline void rf5c68_mem_write(rf5c68_t *c, unsigned offset, uint8_t data)
{
    c->ram[c->wbank | (offset & 0xfff)] = data;
}
/* adds n output samples to l and r (MAME's stream: full scale 32768) */
void rf5c68_render(rf5c68_t *c, int32_t *l, int32_t *r, int n);

#ifdef __cplusplus
}
#endif

#endif
