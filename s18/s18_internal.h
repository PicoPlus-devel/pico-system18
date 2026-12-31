/*
 * System 18 core internals: the machine state shared by the core's files.
 *
 * One machine runs at a time. `m` holds the 68000's side, the mapper, the
 * 8751 and the video; s18_sound.c keeps the sound board (which may run on
 * another core).
 */
#ifndef S18_INTERNAL_H
#define S18_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "s18.h"
#include "s18_port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The board's timing: 262 lines at 57.23 Hz (MAME's screen: 342 x 262);
 * the 68000 at 10 MHz, 666.9 cycles a line (S18_MAIN_PER_FRAME in s18.h).
 * Vblank is lines 224-261: a frame starts at line 224; the tilemaps latch
 * their scroll and page registers at line 261, 37 lines into it. */
#define S18_LINES 262
#define S18_LATCH_LINE 37
#define S18_LINE_CYCLES(n) ((uint32_t)(((uint64_t)(n) * S18_MAIN_PER_FRAME) / S18_LINES))

/* The sound CPU's cycles in a frame: 8 MHz over the same frame (139787); a
 * main CPU cycle (10 MHz) is 4/5 of one. */
#define S18_SOUND_PER_FRAME ((S18_MAIN_PER_FRAME * 4) / 5)

/* The 8751's machine cycles in a frame: 8 MHz / 12 (11649). The 68000 and
 * the 8751 run in turn in slices of 1/6000 s, MAME's quantum for them:
 * 1666 cycles of the 68000, 111 of the 8751. */
#define S18_MCU_PER_FRAME 11649
#define S18_MCU_SLICE 1666

/* One of the 315-5195's 8 regions after the game's programming, see s18.c */
typedef struct
{
    const uint16_t *ptr; /* words of the 64 KB page (with its mirroring), or NULL */
    uint32_t mask;       /* the page's address bits that reach ptr */
    uint8_t type;        /* S18_PG_* */
} s18_page_t;

typedef struct
{
    uint16_t *ptr;
    uint32_t mask;
    uint8_t type;
} s18_wpage_t;

/* what a page of the 68000's address space is */
enum
{
    S18_PG_MAPPER = 0, /* the 315-5195's registers (the low byte; nothing mapped) */
    S18_PG_ROM,        /* reads only; writes are ignored */
    S18_PG_RAM,        /* work RAM, tile RAM, text RAM, sprite RAM */
    S18_PG_PALETTE,
    S18_PG_IO,         /* the 315-5296 I/O chip, the special ports, the VDP mixing latch */
    S18_PG_VDP,        /* the 315-5313 VDP's ports */
    S18_PG_BANKS,      /* writes set the tile and sprite banks (reads are ROM) */
    S18_PG_NONE        /* nothing: writes ignored */
};

/* A frame's replies of the sound board (port c0), at the main CPU's cycles
 * of the frame. */
#define S18_REPLY_SLOTS 4 /* more than S18_REPLY_DELAY */
#define S18_MAX_REPLIES 8 /* Moonwalker: at most 2 a frame; the other games none */
typedef struct
{
    uint32_t frame; /* the frame these are of; UINT32_MAX: none */
    uint32_t n;
    uint32_t cycle[S18_MAX_REPLIES];
    uint8_t value[S18_MAX_REPLIES];
} s18_replies_t;

typedef struct
{
    int set; /* s18_set_id_t, or -1 */
    int variant;
    int romboard; /* s18_romboard_t */
    int has_mcu;
    s18_fmt_t fmt;
    int samplerate;

    /* the data, see s18_part_t */
    const uint8_t *part[S18_P_COUNT];
    uint32_t part_size[S18_P_COUNT];

    /* the RAM, 16-bit words in the host's order */
    uint16_t workram[0x2000];  /* 16 KB */
    uint16_t tileram[0x8000];  /* 64 KB: 16 pages of 64x32 */
    uint16_t textram[0x800];   /* 4 KB: the text layer, then the tilemaps' registers */
    uint16_t palram[0x800];    /* 2048 colours */
    uint16_t sprram[0x400];    /* 128 sprites of 8 words */

    /* the 315-5195 */
    uint8_t mapper[0x20];
    uint8_t to_sound;
    uint8_t from_sound; /* the sound board's reply, read at mapper register 3 */

    /* the 315-5296 I/O chip: the output latches of ports A-H, the port
     * directions (bit n: port n is an output), the CNT register */
    uint8_t io_latch[8];
    uint8_t io_dir;
    uint8_t io_cnt;

    /* the video */
    uint32_t tile_base[8];     /* tile banks of 1024: the part's first tile of each */
    uint8_t sprite_bank[16];   /* the sprite chip's banks of 128 KB; 255: none */
    uint8_t vdp_enable;        /* CNT2 */
    uint8_t vdp_mixing;        /* the latch at 0x2000 of the I/O region */
    uint8_t grayscale;         /* port D b6 low (MAME stores it, nothing draws it) */
    uint8_t display_enable;
    uint8_t flip;
    uint16_t latched_page[4], latched_xscroll[4], latched_yscroll[4]; /* fg, bg, alternate fg, bg */
    uint8_t palette_dirty;

    uint8_t dsw[S18_DIP_PORTS];
    uint8_t controls; /* s18_controls_t */
    uint8_t coin1; /* coin 1's bit at the SERVICE port */
    uint32_t inputs;

    s18_event_t events[S18_MAX_EVENTS];
    int nevents;
    uint32_t frame; /* frames run since s18_reset */

    /* the sound board's replies of the last frames, frame k in slot k mod
     * S18_REPLY_SLOTS: written by s18_sound_frame (on the board on core1),
     * read by s18_run_frame of frame k + S18_REPLY_DELAY. The slot is next
     * written by frame k + S18_REPLY_SLOTS, which is not made before frame
     * k + S18_REPLY_SLOTS has run. */
    s18_replies_t replies[S18_REPLY_SLOTS];

    s18_stats_t stats;
    uint32_t fast_bytes;
} s18_t;

extern s18_t m;

/* s18.c: the 68000's cycle of the frame now */
uint32_t s18_main_cycle_now(void);

/* s18_video.c */
void s18_video_init(void);
void s18_video_reset(void);
/* the tile and sprite banks as at power-on */
void s18_video_reset_banks(void);

/* s18_controls.c: the guns and the trackballs. Their inputs of a frame, the
 * I/O region's 3000-3fff (reads: 0 where nothing answers), the sights over a
 * finished row. */
void s18_controls_reset(void);
void s18_controls_frame(uint32_t inputs);
int s18_controls_read(unsigned offset, unsigned *v);
void s18_controls_write(unsigned offset, unsigned v);
void s18_controls_row(uint16_t *d, int y);

/* s18_guard.c (its other functions are in s18.h) */
int s18_guard_alloc(s18_alloc_fn slow);
/* before the frame's sprite list, colours and layers are taken */
void s18_guard_begin(void);
/* What a flash can come from. The drawing asks s18_guard_hold() for the value
 * to show: the machine's v, or while the thing flashes one that stays. */
enum
{
    S18_HOLD_PAL = 0,                          /* the palette, as RGB555 */
    S18_HOLD_CRAM = S18_HOLD_PAL + 2048,       /* the VDP's */
    S18_HOLD_PAGE = S18_HOLD_CRAM + 64,        /* the tilemaps' page registers */
    S18_HOLD_HSCROLL = S18_HOLD_PAGE + 4,      /* the VDP's planes, scrolled as a whole */
    S18_HOLD_TEXT = S18_HOLD_HSCROLL + 2,      /* the tile that fills the text layer, or 0 */
    S18_HOLDS
};
uint16_t s18_guard_hold(int item, uint16_t v);
int s18_guard_held(int item);             /* it is being held */
int s18_guard_holds(int first, int count); /* one of these is (or a neighbour in the same 32) */
int s18_guard_fresh(void);                /* it knows no value yet: ask for all of them */
/* the text layer's visible rows to draw (S18_H / 8 rows of 64), for the
 * machine's, which one tile fills (or 0) */
#define S18_TEXT_WORDS (S18_H / 8 * 64)
const uint16_t *s18_guard_text(const uint16_t *cells_now, uint16_t fill);

/* one of the 8 tile banks: 1024 tiles of the region from bank * 1024 on */
void s18_video_tile_bank(int i, unsigned bank);
/* line 261: the tilemaps' scroll and page registers */
void s18_video_latch(void);
/* at the start: which tiles are empty */
void s18_video_scan_tiles(void);

/* s18_sound.c */
/* the set's sound board, with fast (or NULL) for the hot start of its
 * program */
void s18_sound_start(s18_alloc_fn fast);
/* the sound board's memory (RAM, wave memory, the YM3438s' tables) from
 * slow, once; 0 without it */
int s18_sound_alloc(s18_alloc_fn fast, s18_alloc_fn slow);

/* --- Profiling ---------------------------------------------------------------
 * In S18_FRAME_STATS builds: CPU cycles summed per part of the frame into
 * s18_prof[]: 0 the 68000 (7 the 8751 included), 1 the sound board (2 the
 * YM3438s, 3 the RF5C68 included), 4 drawing (5 the tilemaps and 6 the
 * sprites included; of 5: 8 the foreground, 9 the background, 10 the text;
 * of 0: 11 the 68000's own runs, 12 the slow side of its bus; of 4: 13 the
 * VDP's lines; of 1: 14 the Z80's own runs (what it renders and writes to
 * the chips not counted), 15 mixing the frame's sound out, 16 the YM3438
 * register writes).
 * The board provides s18_cycles() and prints the sums. */
#if S18_FRAME_STATS
#define S18_NPROF 17
extern uint32_t s18_prof[S18_NPROF];
uint32_t s18_cycles(void);
#define S18_PROF_START(t) const uint32_t t = s18_cycles()
#define S18_PROF_ADD(i, t) (s18_prof[i] += s18_cycles() - (t))
#else
#define S18_PROF_START(t) ((void)0)
#define S18_PROF_ADD(i, t) ((void)0)
#endif

#ifdef __cplusplus
}
#endif

#endif
