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
/* The horizontal scroll of planes A and B when they scroll as a whole, and
 * what is drawn instead while the flashing guard holds it (s18_vdp_hold). */
int s18_vdp_hscroll(uint16_t hs[2]); /* 0: they do not, or no VDP */
extern uint16_t s18_vdp_hold[2];
extern uint8_t s18_vdp_held;

/* VRAM from the slow allocator, once. Returns 0 without it. */
int s18_vdp_alloc(s18_alloc_fn slow);
void s18_vdp_reset(void);
/* reg: the word in the VDP's 16 bytes (0-1 data, 2-3 control, 4-7 HV) */
void s18_vdp_write(unsigned reg, unsigned v, unsigned mask);
unsigned s18_vdp_read(unsigned reg, int vblank, unsigned line);
/* before a picture's first line, when the machine stands still */
void s18_vdp_begin(void);
/* Draws screen line y (0-223) of the VDP as MAME's raw line holds it: per
 * pixel 0 where only the backdrop shows (System 18 never shows it), else
 * the CRAM index (colour << 4 | pen, pen not 0). To s18_vdp_pixels, 320
 * bytes; the columns past the screen width (H32) are 0. Returns 0 when the
 * whole line is 0 (the bytes are then not valid), 2 when no pixel of it is,
 * or else 1 (also for some lines without such pixels). */
int s18_vdp_line(int y);
extern const uint8_t *const s18_vdp_pixels;

#ifdef __cplusplus
}
#endif

#endif
