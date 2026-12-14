/*
 * The 315-5313 VDP's memory side; see s18_vdp.c.
 */
#ifndef S18_VDP_H
#define S18_VDP_H

#include <stdint.h>

#include "s18.h"

#ifdef __cplusplus
extern "C" {
#endif

extern uint8_t *s18_vdp_vram;     /* 64 KB, big-endian bytes */
extern uint16_t s18_vdp_cram[64];  /* 0000BBB0GGG0RRR0 */
extern uint16_t s18_vdp_vsram[64];
extern uint8_t s18_vdp_regs[24];
extern uint8_t s18_vdp_cram_dirty;

/* VRAM from the slow allocator, once. Returns 0 without it. */
int s18_vdp_alloc(s18_alloc_fn slow);
void s18_vdp_reset(void);
/* reg: the word in the VDP's 16 bytes (0-1 data, 2-3 control, 4-7 HV) */
void s18_vdp_write(unsigned reg, unsigned v, unsigned mask);
unsigned s18_vdp_read(unsigned reg, int vblank, unsigned line);
/* Draws screen line y (0-223) of the VDP as MAME's raw line holds it: per
 * pixel 0 where only the backdrop shows (System 18 never shows it), else
 * the CRAM index (colour << 4 | pen, pen not 0). out: 320 bytes; the
 * columns past the screen width (H32) are 0. Returns 0 when the whole line
 * is 0, and out is then not written; else 1. */
int s18_vdp_line(int y, uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif
