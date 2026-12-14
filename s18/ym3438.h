/*
 * The YM3438 (OPN2C) of Sega System 18, from MAME 0.229's fm2612.cpp (license
 * GPL-2.0+, copyright-holders Jarek Burczynski, Tatsuyuki Satoh); see
 * ym3438.c.
 */
#ifndef YM3438_H
#define YM3438_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define YM3438_CHIPS 2

typedef struct ym2612_state ym3438_t;

typedef void *(*ym3438_alloc_fn)(uint32_t size);
/* timer c (0 A, 1 B) started to overflow in cnt chip clocks, or stopped
 * (cnt 0); MAME's FM_TIMERHANDLER */
typedef void (*ym3438_timer_fn)(void *param, int c, int cnt, int clock);
/* the chip's IRQ output */
typedef void (*ym3438_irq_fn)(void *param, int irq);

/* The tables, once: tl_tab and sin_tab (15 KB, read for every operator and
 * sample) from fast when it has room, the rest (80 KB in all) from slow.
 * Returns 0 without the memory. */
int ym3438_tables(ym3438_alloc_fn fast, ym3438_alloc_fn slow);

/* Chip index (0..YM3438_CHIPS-1) at clock, rendered at rate samples a second
 * (any rate: the chip's steps are scaled to it). NULL before ym3438_tables. */
ym3438_t *ym3438_init(int index, int clock, int rate, ym3438_timer_fn timer_handler, ym3438_irq_fn irq_handler,
                      void *param);
void ym3438_reset(ym3438_t *chip);
/* a: the address lines (0 address 0, 1 data 0, 2 address 1, 3 data 1);
 * returns the IRQ output */
int ym3438_write(ym3438_t *chip, int a, uint8_t v);
uint8_t ym3438_read(ym3438_t *chip, int a);
/* the caller's timer c overflowed; returns the IRQ output */
int ym3438_timer_over(ym3438_t *chip, int c);
/* the status flags (timer A b0, B b1) */
uint8_t ym3438_status(const ym3438_t *chip);
/* n samples of the two outputs (as MAME's stream: full scale 32768) */
void ym3438_render(ym3438_t *chip, int32_t *l, int32_t *r, int n);

#ifdef __cplusplus
}
#endif

#endif
