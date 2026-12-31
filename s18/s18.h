/*
 * Sega System 18, the emulated board (Moonwalker, Shadow Dancer, Alien Storm
 * and seven more games), for the Frens family of RP2350 emulators. Built from
 * pico-system16's System 16B core.
 *
 * Plain C with no Pico dependencies: the same sources build for the board
 * and for the host harness in hosttest/. One set runs at a time.
 *
 * The board, after MAME's sega/segas18.cpp and segas18_v.cpp with their
 * devices sega/315_5195.cpp (the memory mapper), sega/315_5296.cpp (the I/O
 * chip), segaic16.cpp (the tilemaps and the palette) and sega16sp.cpp (the
 * sprites) (license BSD-3-Clause, Aaron Giles; 315_5296: hap):
 *   - a 68000 at 10 MHz behind the 315-5195 memory mapper, which the game
 *     programs: where its ROM, RAM, video RAM and I/O sit in the address
 *     space;
 *   - an Intel 8751 MCU at 8 MHz, which reaches the 68000 through the mapper
 *     (its interrupts, and reads and writes of its memory) and gives the
 *     68000 its interrupts;
 *   - the 315-5296 I/O chip: the inputs, the DIP switches, the video control
 *     and the tile banks;
 *   - two scrolling tilemaps of 1024x512 (each four of 16 pages of 64x32
 *     tiles of 8x8, 3 bits a pixel, from 8 banks of 1024 tiles), with row and
 *     column scroll and an alternate set per 8 rows, and a fixed text layer;
 *   - sprites of any width and height, zoomed, with shadows and four
 *     priorities against the tilemaps;
 *   - 2048 colours of 5 bits a component, each with a shadow or highlight
 *     colour;
 *   - a 315-5313 VDP (the Mega Drive's) whose layer is mixed in between the
 *     others (phase 2; a stand-in for now);
 *   - a sound board fed by a latch: a Z80 at 8 MHz with two YM3438s and an
 *     RF5C68 (phase 3; silent for now).
 * The raster is 320x224 at 57.23 Hz.
 *
 * Speed. One frame of the board runs per frame of the display (60 Hz): the
 * game runs 4.8% fast.
 *
 * Video. The picture is drawn in bands of rows into the canvas of the
 * framework (s18_render_rows), from the machine's RAM as it is, right after
 * a frame (s18_run_frame), which ends at the start of vblank.
 *
 * Sound. The main CPU reaches the sound board through the latch and its
 * interrupt; no 68000 program reads the board's reply (mapper register 3;
 * Moonwalker's 8751 does), so the sound board runs a frame after the main CPU,
 * from the frame's list of timestamped writes (s18_sound.c). On the board that is on
 * core1.
 */
#ifndef S18_CORE_H
#define S18_CORE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The picture. */
#define S18_W 320
#define S18_H 224

/* The games. */
typedef enum
{
    S18_SET_MWALK = 0,
    S18_SET_SHDANCER,
    S18_SET_ASTORM,
    S18_SET_BLOXEED,
    S18_SET_CLTCHITR,
    S18_SET_DDCREW,
    S18_SET_DESERTBR,
    S18_SET_HAMAWAY,
    S18_SET_LGHOST,
    S18_SET_WWALLYJ,
    S18_SET_COUNT
} s18_set_id_t;

/* Pixel format of the canvas: RGB555 (bit 15 is used by the renderer). */
typedef enum
{
    S18_FMT_RGB555 = 0
} s18_fmt_t;

/* Inputs, active high: player 1 in bits 0..6, player 2 the same in bits
 * 8..14. */
#define S18_IN_LEFT 0x01
#define S18_IN_RIGHT 0x02
#define S18_IN_UP 0x04
#define S18_IN_DOWN 0x08
#define S18_IN_B1 0x10
#define S18_IN_B2 0x20
#define S18_IN_B3 0x40
#define S18_IN_P2(b) ((uint32_t)(b) << 8)
#define S18_IN_START1 0x10000u
#define S18_IN_START2 0x20000u
#define S18_IN_COIN1 0x40000u
#define S18_IN_COIN2 0x80000u
#define S18_IN_SERVICE 0x100000u

/* --- File access, implemented by the board (FatFs) and the host (stdio) --- */

typedef void (*s18_dir_cb)(void *arg, const char *name, uint32_t size, int is_dir);

typedef struct
{
    void *ctx;
    /* Calls cb for every entry of dir; returns 0 when dir cannot be opened. */
    int (*list_dir)(void *ctx, const char *dir, s18_dir_cb cb, void *arg);
    void *(*open)(void *ctx, const char *path);
    uint32_t (*size)(void *ctx, void *file);
    /* Returns the number of bytes read, or -1. */
    int (*read_at)(void *ctx, void *file, uint32_t offset, void *buf, uint32_t len);
    void (*close)(void *ctx, void *file);
    /* The loader's scratch memory, all freed before it returns: the list of a
     * folder's files, a 4 KB read buffer, the inflate state (about 8 KB) and
     * its window (32 KB).
     * NULL for malloc and free. */
    void *(*alloc)(void *ctx, uint32_t size);
    void (*free)(void *ctx, void *p);
} s18_io_t;

/* --- The ROM sets ----------------------------------------------------------- */

/* The regions the files are loaded into. MAME loads the 68000's program and
 * the sprites a byte from each of two files in turn (ROM_LOAD16_BYTE): each
 * such lane of bytes is a region of its own, put together by s18_load. */
typedef enum
{
    S18_R_MAIN_EVEN = 0, /* the 68000's program, the bytes at even addresses */
    S18_R_MAIN_ODD,
    S18_R_TILES,        /* three bit planes, one after the other */
    S18_R_SPRITES_EVEN, /* the sprites, the high bytes of their words */
    S18_R_SPRITES_ODD,
    S18_R_SOUND, /* the Z80's program at 0, its 8 KB banks (2 MB) */
    S18_R_MCU,   /* the 8751's program */
    S18_R_COUNT
} s18_region_t;

typedef struct
{
    const char *name; /* MAME's name, for messages */
    uint32_t crc;
    uint32_t size;
    uint8_t region; /* s18_region_t */
    uint32_t offset; /* in the region */
    /* 0: every variant of the set needs the file; else the variants (bit v)
     * whose own file it is */
    uint16_t variants;
} s18_romfile_t;

#define S18_MAX_VARIANTS 8

/* The ROM boards (MAME's segas18 ROM boards): where the ROMs sit. */
typedef enum
{
    S18_ROMBOARD_5874 = 0, /* 171-5874: Moonwalker, Alien Storm, Bloxeed */
    S18_ROMBOARD_SHADOW,   /* MAME's 171_SHADOW: Shadow Dancer */
    S18_ROMBOARD_5987,     /* 171-5987: tile and sprite banks written at region 1 */
    S18_ROMBOARD_7525      /* 837-7525: Hammer Away, tile banks written there */
} s18_romboard_t;

/* The data a game runs from is kept a bank at a time, and banks that hold the
 * same (often empty) are kept once: the largest games only fit 8 MB of PSRAM
 * that way. */
typedef enum
{
    S18_BANKS_MAIN = 0, /* 64 KB of the 68000's program */
    S18_BANKS_TILES,    /* 1024 tiles */
    S18_BANKS_SPRITES,  /* 64 KB, half a bank of the sprite chip */
    S18_BANKS_COUNT
} s18_banks_t;

/* The DIP switches, as rows of a menu; and the port's own options, which are
 * not on the board (S18_DIP_OPTS: S18_OPT_*). */
typedef enum
{
    S18_DIP_DSW1 = 0, /* the coinage */
    S18_DIP_DSW2,     /* the game's own */
    S18_DIP_OPTS,
    S18_DIP_PORTS
} s18_dip_port_t;

/* Shadow Dancer: the yellow and black flashes of stage 2-4's locomotive left
 * out (s18.c); the default, for photosensitive players */
#define S18_OPT_NO_BOSS_FLASH 0x01
/* The other games that flash the picture: show it as it is, without the
 * guard of s18_guard.c */
#define S18_OPT_FLASHING 0x02

typedef struct
{
    const char *label;        /* "Lives" */
    const char *help;         /* at most 40 characters */
    uint8_t port;             /* s18_dip_port_t */
    uint8_t mask;             /* its bits in that port */
    uint8_t count;            /* its choices */
    const char *const *names; /* what each choice is shown as */
    const uint8_t *values;    /* the bits of each choice */
} s18_dip_t;

/* what a player holds */
typedef enum
{
    S18_CTL_JOYSTICK = 0,
    S18_CTL_GUN,  /* Laser Ghost: a gun on a stand, aimed at the screen */
    S18_CTL_BALL  /* Wally: a trackball */
} s18_controls_t;

#define S18_ROT90 1
#define S18_ROT270 2

typedef struct
{
    const char *title;   /* "Moonwalker" */
    const char *folder;  /* below /roms/arcade: "MWALK" */
    const char *mameset; /* "mwalk": the zip the set is usually found in */
    /* The variants in order of preference: MAME's set names, what is shown
     * for each, and their boards. */
    const char *variant_set[S18_MAX_VARIANTS];
    const char *variant_name[S18_MAX_VARIANTS];
    uint8_t variant_board[S18_MAX_VARIANTS]; /* s18_romboard_t */
    /* 0: no MCU; 1: the 8751 runs (its program is in the set) */
    uint8_t variant_mcu[S18_MAX_VARIANTS];
    uint8_t nvariants;
    const s18_romfile_t *files;
    uint8_t nfiles;
    uint32_t region_size[S18_R_COUNT];
    /* the sizes per variant where they differ (MAME's regions of each set),
     * NULL when region_size is every variant's */
    const uint32_t (*variant_region_size)[S18_R_COUNT];
    /* for each bank of the region, the bank of the part that holds it; NULL
     * when every bank has its own */
    const uint8_t *bank_map[S18_BANKS_COUNT];
    uint32_t workram_size; /* 16 KB, or 256 KB */
    const s18_dip_t *dips;
    uint8_t ndips;
    uint8_t dsw[S18_DIP_PORTS]; /* MAME's defaults */
    /* switches of DSW2 the menu does not offer, held at a value per variant
     * whatever the saved settings hold */
    uint8_t dsw2_fixed_mask;
    uint8_t variant_dsw2_fixed[S18_MAX_VARIANTS];
    uint16_t master_q8;         /* the mix's level in Q8, 0: the common one */
    uint8_t nbuttons;           /* the buttons the game has, 1 to 3 */
    uint8_t controls;           /* s18_controls_t */
    uint8_t flashing;           /* it flashes the picture: the guard, and its option */
    uint16_t gain;              /* of the sound, in Q8 (0: 256), so that the games are about as
                                 * loud and their loudest moments just fit in 16 bits */
    uint8_t rot;                /* the monitor is turned: MAME's ROT90 or ROT270 (S18_ROT*), or 0 */
    /* the coin switch of player 1 at the SERVICE port, where it is not bit 0
     * (the cabinets for three players) */
    uint8_t variant_coin1[S18_MAX_VARIANTS];
} s18_set_info_t;

extern const s18_set_info_t s18_sets[S18_SET_COUNT];

/* a variant's size of a region (s18_r_t) */
uint32_t s18_region_size(s18_set_id_t set, int variant, int region);

/* a variant's number of banks of a kind (s18_banks_t) in its region, and how
 * many the part keeps (*kept, or NULL) */
int s18_banks(s18_set_id_t set, int variant, int kind, int *kept);

/* The switches a menu offers for a variant, and how many. */
const s18_dip_t *s18_variant_dips(s18_set_id_t set, int variant, int *count);

/* The ports (S18_DIP_PORTS bytes) a variant starts with: MAME's defaults. */
void s18_dip_defaults(s18_set_id_t set, int variant, uint8_t *ports);

/* The choice these ports hold for a switch, or -1 if they hold none of them. */
int s18_dip_choice(const s18_dip_t *d, const uint8_t *ports);

/* Puts a choice of a switch into the ports. */
void s18_dip_select(const s18_dip_t *d, uint8_t *ports, int choice);

/* A mask of a set's files: bit i = files[i]. */
typedef uint64_t s18_files_t;

/* The files of the set's variant v. */
s18_files_t s18_variant_files(s18_set_id_t set, int v);

/* The first variant (in order of preference) whose files are all in found, or
 * -1. */
int s18_variant_found(s18_set_id_t set, s18_files_t found);

/* The variant closest to complete: for listing the missing files. */
int s18_variant_nearest(s18_set_id_t set, s18_files_t found);

/* The mask of the set's files present in dir (and dir/<mameset>, and
 * dir/<variant set> for an unzipped merged set), from the zip directories and
 * the CRCs of loose files, without loading anything. */
s18_files_t s18_probe(s18_set_id_t set, const s18_io_t *io, const char *dir);

/* The ROM loader: loads the files in `want` from dir, giving each (i = its
 * index in the set's files) to put() a piece at a time, from its start to its
 * end. A file that turns out damaged is not in the mask of the files found
 * that is returned, and may be given again from another place. */
typedef void (*s18_put_fn)(void *arg, int i, uint32_t ofs, const uint8_t *data, uint32_t len);
s18_files_t s18_load_files(s18_set_id_t set, s18_files_t want, const s18_io_t *io, const char *dir, s18_put_fn put,
                           void *arg);

/* --- The machine's data ---------------------------------------------------
 * What the machine runs from, built from the ROMs in memory from alloc (PSRAM
 * on the board). */
typedef enum
{
    S18_P_MAIN = 0, /* the 68000's program, 16-bit words in the host's order */
    S18_P_TILES,    /* tiles of 8x8, 4 bits a pixel, 32 bytes each */
    S18_P_SPRITES,  /* 16-bit words in the host's order, 4 pixels each */
    S18_P_SOUND,    /* MAME's soundcpu region */
    S18_P_MCU,      /* the 8751's program (4 KB), when the variant has one */
    S18_P_COUNT
} s18_part_t;

#define S18_ALL_PARTS ((1u << S18_P_COUNT) - 1)

/* Loads the set's variant v from dir into memory from alloc: the parts in the
 * mask, bit S18_P_*. Fills their parts[] (and sizes; the others' NULL and 0)
 * and returns the mask of files found; the parts are complete only when it is
 * s18_parts_files() of the same mask. */
s18_files_t s18_load(s18_set_id_t set, int v, const s18_io_t *io, const char *dir, void *(*alloc)(uint32_t),
                     void (*free_fn)(void *), unsigned mask, const uint8_t **parts, uint32_t *part_sizes);

/* The files of the variant that the parts in the mask are made from. */
s18_files_t s18_parts_files(s18_set_id_t set, int v, unsigned mask);

/* When set: called after each file of a load with the bytes done and the
 * total. */
extern void (*s18_load_progress)(uint32_t done, uint32_t total);

/* Each part's size for the variant (0: the variant has none). */
void s18_part_sizes(s18_set_id_t set, int v, uint32_t *sizes);

/* The sound part holds only the 8 KB banks of MAME's 2 MB sound region that
 * a ROM fills, in order, then one bank of FF for all the others (the region
 * is ROMREGION_ERASEFF): map[b] is region bank b's bank in the part. Returns
 * the part's number of banks; map may be NULL. */
#define S18_SOUND_BANKS 256
int s18_sound_bank_map(s18_set_id_t set, int v, uint16_t *map);


/* --- Life cycle ------------------------------------------------------------ */

/* Once, before anything else. */
void s18_init(s18_fmt_t fmt, int samplerate);

/* Memory the core keeps for good in SRAM, or NULL when it cannot be had. */
typedef void *(*s18_alloc_fn)(uint32_t size);

/* Memory the board keeps for good, whatever set runs: from `fast` (SRAM on
 * the board) the sound board's RAM and the YM3438s' hot tables (23 KB),
 * from `slow` (PSRAM) the VDP's VRAM, the wave memory and the other tables.
 * Once, after s18_init and before the first s18_start; `fast` memory taken
 * here must stay out of what s18_start gets. Without it, s18_start takes
 * all of this from slow. Returns 0 without the memory. */
int s18_alloc(s18_alloc_fn fast, s18_alloc_fn slow);

/* Starts the machine on the parts (which must stay where they are), with
 * `slow` (PSRAM on the board) for its large RAM. Returns 0 when the set is
 * not valid. */
int s18_start(s18_set_id_t set, int variant, const uint8_t *const *parts, const uint32_t *part_sizes,
              s18_alloc_fn fast, s18_alloc_fn slow);

/* The running set, or -1. */
int s18_running(void);

/* Power-on reset. */
void s18_reset(void);

/* The DIP switches (S18_DIP_PORTS bytes), seen the next time the game reads
 * them. s18_start sets the defaults. */
void s18_set_dips(const uint8_t *ports);

/* --- Running --------------------------------------------------------------- */

/* The 68000's cycles in a frame: 10 MHz over a frame of 262 lines at
 * 57.23 Hz (MAME: "verified on pcb"). The display paces it at 60 Hz. */
#define S18_MAIN_PER_FRAME 174734

/* Phase 1 diagnostics, counted since the start: what the game does with the
 * parts not emulated yet. */
enum
{
    S18_DBG_VDP_WRITES = 0,
    S18_DBG_VDP_READS,
    S18_DBG_REPLY_READS_68K, /* mapper register 3 read by the 68000 */
    S18_DBG_REPLY_READS_MCU, /* ... by the 8751 */
    S18_DBG_MIX_WRITES,      /* changes of the VDP mixing latch */
    S18_DBG_MIX_LAST,
    S18_DBG_VDP_ENABLES,     /* changes of CNT2 */
    S18_NDBG
};
extern uint32_t s18_dbg[S18_NDBG];

/* Runs a frame of the 68000 (and the 8751) with these inputs (S18_IN_*):
 * from the start of vblank to the start of the next. */
void s18_run_frame(uint32_t inputs);

/* Something the main CPU did to the sound board, at its cycle in the frame. */
typedef struct
{
    uint32_t cycle;
    uint8_t kind; /* S18_EV_* */
    uint8_t value;
} s18_event_t;

#define S18_EV_LATCH 0 /* the sound latch written: its interrupt raised */
#define S18_MAX_EVENTS 64

/* The events of the frame just run, and its number (frames since
 * s18_reset); they stay valid until the next s18_run_frame. */
int s18_take_events(const s18_event_t **events, uint32_t *frame);

/* The sound board: frame `frame` (s18_take_events's number) from those
 * events, n stereo samples (left and right interleaved) at the rate given to
 * s18_init.
 *
 * The board's replies (MAME's write_from_sound: the byte at mapper register
 * 3 and the 8751's INT1; Moonwalker's sound program sends the music's beat
 * this way, and the game waits for it) are kept at their cycles and reach
 * the main board S18_REPLY_DELAY frames later, in s18_run_frame of frame +
 * S18_REPLY_DELAY. The delay lets the sound board run behind the main board,
 * on the other core: the sound of frame k must be made before frame
 * k + S18_REPLY_DELAY runs, and the board hears it that much later too. */
void s18_sound_frame(uint32_t frame, const s18_event_t *events, int nevents, int16_t *audio, int n);
#define S18_REPLY_DELAY 3

/* The sound board's own reset (with s18_reset when it runs elsewhere). */
void s18_sound_reset(void);

/* --- Video ------------------------------------------------------------------ */

/* Once per frame, before its bands: the sprite list and the colours. */
void s18_render_begin(void);

/* Draws rows y0..y1-1 of the picture; `fb` is the canvas pixel of the
 * picture's (0, y0), `stride` the canvas width in pixels. Bands go from the
 * top down. */
void s18_render_rows(uint16_t *fb, int stride, int y0, int y1);

/* A picture that does not go straight to the canvas (s18_guard.c): turned, or
 * while the flashing guard (s18_guard_on(), for the running game) softens
 * something (s18_guard_soft(), after s18_render_begin()). It is drawn in
 * bands of S18_BAND rows aside, S18_W wide, and s18_show_band() brings each
 * to the canvas, which must then still hold the last frame's picture. When it
 * does go there, the guard looks at every band with s18_guard_look(). */
#define S18_BAND 8
int s18_guard_on(void);
int s18_guard_soft(void);
void s18_guard_look(const uint16_t *px, int stride, int y); /* px: row y, on a word's address */
void s18_guard_reset(void); /* when the canvas does not hold the last picture */

/* How the picture lies on the canvas: that of a horizontal game as it is
 * (S18_VIEW_RASTER). A vertical game's (s18_set_info_t's rot) is drawn on its
 * side: S18_VIEW_UPRIGHT turns it up, S18_H wide and S18_W tall, and for a
 * monitor on its side it stays as it is or goes half round
 * (S18_VIEW_TURNED). */
typedef enum
{
    S18_VIEW_RASTER = 0,
    S18_VIEW_TURNED,
    S18_VIEW_UPRIGHT
} s18_view_t;

/* Shows the band of the rows from y on, drawn at `px`; `fb` is the canvas
 * pixel of the top left corner of the picture as it lies there. */
void s18_show_band(uint16_t *fb, int stride, s18_view_t view, const uint16_t *px, int y, int guard);

/* --- Diagnostics ------------------------------------------------------------ */

typedef struct
{
    uint32_t main_pc, sound_pc, mcu_pc;
    uint32_t latch_writes;
    uint32_t max_events, events_dropped;
    uint32_t sprites_drawn;
    uint32_t palette_rebuilds;
    uint32_t main_irqs, sound_irqs, mcu_irqs;
    uint32_t mapper_writes, remaps;
    uint32_t ym_keyons, upd_bytes;
    uint32_t m68k_spins, z80_spins;
    uint32_t sound_replies, replies_dropped; /* the sound board's replies given to the 8751; lost (full) */
} s18_stats_t;

const s18_stats_t *s18_stats(void);

/* The core's SRAM use: the bytes from `fast` at the last s18_start. */
uint32_t s18_fast_bytes(void);

#ifdef __cplusplus
}
#endif

#endif
