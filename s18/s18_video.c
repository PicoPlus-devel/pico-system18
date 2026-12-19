/*
 * Sega System 18: the picture. The layers and their mix after MAME's
 * sega/segas18_v.cpp, sega/segaic16.cpp (System 18 keeps the 16B tilemaps
 * and palette) and sega/sega16sp.cpp (the 16B sprites) (license
 * BSD-3-Clause, Aaron Giles), and MAME's resistor networks
 * (emu/video/resnet.cpp, BSD-3-Clause, Couriersud).
 *
 * The tilemaps: the foreground and the background each show 4 of the 16
 * pages of tile RAM (64x32 tiles of 8x8, a page select register of 4
 * nibbles: upper left, upper right, lower left, lower right) as a virtual
 * map of 1024x512, scrolled; per row of 8 pixels the row scroll table can
 * replace X or switch to the layer's alternate registers, and with column
 * scroll each column of 16 pixels has its own Y. The scroll and page
 * registers are latched at line 261 (s18_video_latch); the tables are read
 * as the picture is drawn. A tile word: b15 priority, b6-12 colour, b0-12
 * the code (b12 picks one of two tile banks of 4096). The text layer is
 * fixed, 40 columns of 28 rows: b15 priority, b9-11 colour, b0-8 the code.
 *
 * The sprites: a list of 128 of 8 words, ended by bit 15 of the third;
 * each is drawn row by row from a word address that steps by its pitch
 * (skipping a row where the vertical zoom carries), 4 pixels a word until a
 * pixel 15, with horizontal zoom. Pens 0 and 15 are transparent; a later
 * sprite covers an earlier one. Colour 63 is a shadow: the pixel under it
 * takes its colour's shadow or highlight (bit 15 of the colour).
 *
 * MAME's screen_update, per pixel: the background (opaque), the
 * foreground, the text, each marking a priority: background 1 (2 for a
 * priority tile), foreground 2 (4), text 4 (8). A sprite of priority p
 * shows where 1 << p is above the marks. Without the display enable, black.
 *
 * System 18 (MAME's sega/segas18_v.cpp) adds the VDP's layer (s18_vdp.c):
 * its line goes in at the slot the mixing latch names: 0 under the
 * background's drawn pixels, 1 over the background, 2 over the foreground,
 * 3 over the text; it marks its priority for the sprites when the latch's
 * bit 0 is set. Tiles come from 8 banks of 1024, set through the I/O
 * chip's port H or, on the newer ROM boards, by writes to the program ROM;
 * those also set the 16 banks of the sprites.
 *
 * Drawn in bands of rows, from the top down, straight into the canvas's
 * colours: the row's sprites first (into a line of their own, with the span
 * they cover), then the tilemaps, marking their priorities only on a row
 * with sprites, then the sprites over the span they cover. A colour's 5-bit
 * components come out of MAME's resistor network unchanged, so a pixel's
 * shadow or highlight follows from the pixel itself: bit 15 of the canvas's
 * pixel (which the HSTX output ignores) holds the colour's bit 15, which
 * picks the highlight.
 */
#include <string.h>

#include "s18_internal.h"
#include "s18_vdp.h"

/* The palette as RGB555, bit 15 the colour's own (highlight rather than
 * shadow). */
static uint16_t S18_RAM_DATA pal16[2048];

/* MAME's resistor weights: normal, shadow, highlight, per 5-bit value */
static uint8_t pal_normal[32], pal_shadow[32], pal_hilight[32];
/* a 5-bit component's shadow and highlight */
static uint8_t S18_RAM_DATA eff5[2][32];

/* a row in the making: the tilemaps' priorities and the sprites, with the
 * span the sprites cover */
static uint8_t S18_RAM_DATA __attribute__((aligned(4))) row_pri[S18_W];
static uint16_t S18_RAM_DATA __attribute__((aligned(4))) row_spr[S18_W];
static int spr_x0, spr_x1;
/* the VDP's line (CRAM indices, 0 nothing) and its colours */
static uint16_t S18_RAM_DATA vdp_pal[64];
/* The columns the line's sprite rows cover, as merged spans, for the mix
 * (spr_x0..spr_x1 when there are more than S18_MAX_SPANS apart). */
#define S18_MAX_SPANS 16
static int16_t S18_RAM_DATA span_a[S18_MAX_SPANS], span_b[S18_MAX_SPANS];
static int nspans, spans_coarse;

static void S18_HOT(add_span)(int a, int b)
{
    if (a < spr_x0)
        spr_x0 = a;
    if (b > spr_x1)
        spr_x1 = b;
    if (spans_coarse)
        return;
    for (int i = 0; i < nspans; i++)
        if (a <= span_b[i] && b >= span_a[i])
        {
            if (a < span_a[i])
                span_a[i] = (int16_t)a;
            if (b > span_b[i])
                span_b[i] = (int16_t)b;
            return;
        }
    if (nspans == S18_MAX_SPANS)
    {
        spans_coarse = 1;
        return;
    }
    span_a[nspans] = (int16_t)a;
    span_b[nspans++] = (int16_t)b;
}
/* the text layer's rows (of 8 lines) with a tile to draw, from
 * s18_render_begin */
static uint32_t text_rows;
static void text_rows_scan(void);
static void vdp_palette(void);

/* The sprites of the frame, in list order, with where their drawing is. */
typedef struct
{
    int16_t top, bottom;  /* screen lines [top, bottom) */
    int16_t xpos;         /* sprite space: 184 is the screen's column 0 */
    int8_t pitch;
    uint8_t flip;
    uint8_t vzoom, hzoom;
    uint8_t half[2]; /* the bank's halves of 64 KB in the part (S18_BANKS_SPRITES) */
    uint16_t colpri;
    /* where the drawing is: the next row, its address before the step, the
     * vertical zoom's accumulator */
    int16_t y;
    uint16_t addr;
    uint8_t zacc;
} spr_t;

/* the tilemaps' pages and the text layer's rows as they are drawn: the
 * machine's, or what the flashing guard holds */
static uint16_t page[4];
static const uint16_t *text_cells = m.textram;

static spr_t S18_RAM_DATA spr[128];
static int nspr;
/* those on the line (sprites_line), and the lines that holds for */
static uint8_t S18_RAM_DATA on_line[128];
static int n_on_line, on_line_from, on_line_to;

/* The host harness's choice of what is drawn (--layers): bit 0 the text,
 * 1 the foreground, 2 the background, 3 the sprites. */
int s18_video_mask = 31;

/* ---------------------------------------------------------------------------
 * The palette
 * ------------------------------------------------------------------------ */

/* MAME's compute_resistor_weights for one network of `n` resistors (0: none)
 * between 0 and 255, auto-scaled: the voltage of each resistor alone pulled
 * high, the others low. */
static void resistor_weights(const int *r, int n, double *w)
{
    double sum = 0;
    for (int i = 0; i < n; i++)
    {
        w[i] = 0;
        if (!r[i])
            continue;
        double g0 = 1e-12, g1 = 1e-12; /* the conductances to ground and to Vcc */
        for (int j = 0; j < n; j++)
        {
            if (!r[j])
                continue;
            if (j == i)
                g1 += 1.0 / r[j];
            else
                g0 += 1.0 / r[j];
        }
        const double r0 = 1.0 / g0, r1 = 1.0 / g1;
        w[i] = 255.0 * r0 / (r1 + r0);
        sum += w[i];
    }
    for (int i = 0; i < n; i++)
        w[i] *= 255.0 / sum;
}

static uint8_t combine(const double *w, int v, int b5)
{
    double s = 0;
    for (int i = 0; i < 5; i++)
        if (v & (1 << i))
            s += w[i];
    if (b5)
        s += w[5];
    int x = (int)(s + 0.5);
    return (uint8_t)(x > 255 ? 255 : x);
}

void s18_video_init(void)
{
    /* MAME's sega_16bit_common_base::palette_init */
    static const int res_normal[6] = {3900, 2000, 1000, 1000 / 2, 1000 / 4, 0};
    static const int res_sh[6] = {3900, 2000, 1000, 1000 / 2, 1000 / 4, 470};
    double wn[6], wsh[6];
    resistor_weights(res_normal, 6, wn);
    resistor_weights(res_sh, 6, wsh);
    for (int v = 0; v < 32; v++)
    {
        pal_normal[v] = combine(wn, v, 0);
        pal_shadow[v] = combine(wsh, v, 0);
        pal_hilight[v] = combine(wsh, v, 1);
    }
    /* the normal colours' 5-bit components are their values (pal_normal[v]
     * >> 3 == v): the effects by component */
    for (int v = 0; v < 32; v++)
    {
        eff5[0][pal_normal[v] >> 3] = (uint8_t)(pal_shadow[v] >> 3);
        eff5[1][pal_normal[v] >> 3] = (uint8_t)(pal_hilight[v] >> 3);
    }
    for (int x = 0; x < S18_W; x++)
        row_spr[x] = 0xffff;
    nspr = 0;
}

void s18_video_reset_banks(void)
{
    for (int i = 0; i < 8; i++)
        s18_video_tile_bank(i, (unsigned)i);
    for (int i = 0; i < 16; i++)
        m.sprite_bank[i] = (uint8_t)i;
}

void s18_video_tile_bank(int i, unsigned bank)
{
    const uint8_t *map = s18_sets[m.set].bank_map[S18_BANKS_TILES];
    bank %= (unsigned)s18_banks((s18_set_id_t)m.set, m.variant, S18_BANKS_TILES, NULL);
    m.tile_base[i] = (map ? map[bank] : bank) << 10;
}

void s18_video_reset(void)
{
    nspr = 0;
    m.palette_dirty = 1;
}

static inline uint16_t rgb555(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
}

static void rebuild_palette(void)
{
    const int all = s18_guard_fresh();
    for (int i = 0; i < 2048; i++)
    {
        const uint16_t v = m.palram[i]; /* sBGR BBBB GGGG RRRR */
        const int r = ((v >> 12) & 0x01) | ((v << 1) & 0x1e);
        const int g = ((v >> 13) & 0x01) | ((v >> 3) & 0x1e);
        const int b = ((v >> 14) & 0x01) | ((v >> 7) & 0x1e);
        uint16_t c = (uint16_t)(rgb555(pal_normal[r], pal_normal[g], pal_normal[b]) | (v & 0x8000));
        if (c != pal16[i] || all || s18_guard_held(S18_HOLD_PAL + i))
            c = s18_guard_hold(S18_HOLD_PAL + i, c);
        pal16[i] = c;
    }
    m.palette_dirty = 0;
    m.stats.palette_rebuilds++;
}

/* ---------------------------------------------------------------------------
 * The registers latched at line 261
 * ------------------------------------------------------------------------ */

void S18_HOT(s18_video_latch)(void)
{
    for (int i = 0; i < 4; i++)
    {
        m.latched_page[i] = m.textram[0xe80 / 2 + i];
        m.latched_yscroll[i] = m.textram[0xe90 / 2 + i];
        m.latched_xscroll[i] = m.textram[0xe98 / 2 + i];
    }
}

/* ---------------------------------------------------------------------------
 * The sprites' list
 * ------------------------------------------------------------------------ */

void S18_HOT(s18_render_begin)(void)
{
    if (m.set < 0)
        return;
    s18_guard_begin();
    if (m.palette_dirty || s18_guard_holds(S18_HOLD_PAL, 2048))
        rebuild_palette();
    if (s18_vdp_cram_dirty || s18_guard_holds(S18_HOLD_CRAM, 64))
        vdp_palette();
    for (int i = 0; i < 4; i++)
        page[i] = s18_guard_hold(S18_HOLD_PAGE + i, m.latched_page[i]);
    uint16_t hs[2];
    s18_vdp_held = 0;
    if (s18_vdp_hscroll(hs))
        for (int i = 0; i < 2; i++)
        {
            s18_vdp_hold[i] = s18_guard_hold(S18_HOLD_HSCROLL + i, hs[i]);
            s18_vdp_held |= s18_vdp_hold[i] != hs[i];
        }
    s18_vdp_begin();
    const uint8_t *map = s18_sets[m.set].bank_map[S18_BANKS_SPRITES];
    const int numbanks = s18_banks((s18_set_id_t)m.set, m.variant, S18_BANKS_SPRITES, NULL) / 2;
    nspr = 0;
    for (int s = 0; s < 128; s++)
    {
        const uint16_t *d = &m.sprram[s * 8];
        if (d[2] & 0x8000)
            break; /* the end of the list */
        const int bottom = d[0] >> 8, top = d[0] & 0xff;
        int bank = m.sprite_bank[(d[4] >> 8) & 0xf];
        if ((d[2] & 0x4000) || top >= bottom || bank == 255 || !numbanks)
            continue;
        if (top >= S18_H)
            continue;
        bank %= numbanks;
        spr_t *t = &spr[nspr++];
        for (int h = 0; h < 2; h++)
            t->half[h] = map ? map[bank * 2 + h] : (uint8_t)(bank * 2 + h);
        t->top = (int16_t)top;
        t->bottom = (int16_t)bottom;
        t->xpos = (int16_t)(d[1] & 0x1ff);
        t->pitch = (int8_t)(d[2] & 0xff);
        t->flip = (d[2] & 0x100) ? 1 : 0;
        t->vzoom = (uint8_t)((d[5] >> 5) & 0x1f);
        t->hzoom = (uint8_t)(d[5] & 0x1f);
        t->colpri = (uint16_t)(((d[4] & 0xff) << 4) | (((d[1] >> 9) & 0xf) << 12));
        t->y = (int16_t)top;
        t->addr = d[3];
        t->zacc = 0;
    }
    on_line_from = on_line_to = 0; /* the first line finds its sprites */
    m.stats.sprites_drawn = (uint32_t)nspr;
    text_rows_scan();
}

/* One row of a sprite into row_spr: MAME's sega_sys16b_sprite_device::draw,
 * the row's address already stepped. */
static void S18_HOT(sprite_row)(const spr_t *t, uint16_t addr)
{
    /* each half of the bank, for addresses as they are in the bank */
    const uint16_t *const base = (const uint16_t *)m.part[S18_P_SPRITES];
    const uint16_t *const data[2] = {base + t->half[0] * 0x8000, base + t->half[1] * 0x8000 - 0x8000};
#define S18_SPR_WORD(adr) (data[(adr) >> 15][adr])
    const int hzoom = t->hzoom;
    const uint16_t colpri = t->colpri;
    int xacc = 4 * hzoom;
    int x = t->xpos;
    const int xpos = t->xpos;
    uint16_t a = t->flip ? (uint16_t)(addr + 1) : (uint16_t)(addr - 1);
    if (hzoom == 0)
    {
        /* No horizontal zoom: every pixel is drawn, on the next column, so x
         * moves 4 a word and the 511-pixel limit below (checked at a word)
         * is never met; the row ends at a word whose last pixel is 15. The
         * span covered is set once, from where the row starts and ends. */
        const int flip = t->flip;
        for (;;)
        {
            a = (uint16_t)(flip ? a - 1 : a + 1);
            const uint32_t w = S18_SPR_WORD(a);
            /* the 4 pixels in drawing order, the first in the top nibble */
            const uint32_t px = flip ? ((w & 0x000f) << 12) | ((w & 0x00f0) << 4) | ((w & 0x0f00) >> 4) | (w >> 12)
                                     : w;
            const unsigned sx = (unsigned)(x - 184);
            if (sx <= S18_W - 4)
            {
                uint16_t *o = &row_spr[sx];
#define S18_SPR(k)                                                                                                     \
    {                                                                                                                  \
        const uint32_t c = (px >> (12 - 4 * (k))) & 0xf;                                                                \
        if (c != 0 && c != 15)                                                                                         \
            o[k] = (uint16_t)(colpri | c);                                                                             \
    }
                S18_SPR(0); S18_SPR(1); S18_SPR(2); S18_SPR(3);
#undef S18_SPR
            }
            else
            {
                for (int k = 0; k < 4; k++)
                {
                    const uint32_t c = (px >> (12 - 4 * k)) & 0xf;
                    const unsigned kx = sx + (unsigned)k;
                    if (kx < S18_W && c != 0 && c != 15)
                        row_spr[kx] = (uint16_t)(colpri | c);
                }
            }
            x += 4;
            if ((px & 0xf) == 15)
                break;
        }
        int x0 = xpos - 184, x1 = x - 184;
        if (x0 < 0)
            x0 = 0;
        if (x1 > S18_W)
            x1 = S18_W;
        if (x0 < x1)
            add_span(x0, x1);
        return;
    }
    /* Zoomed: a pixel is left out when the accumulator overflows. The row
     * ends after a word whose last pixel is 15, or 511 columns on. The span
     * is from where it starts to where it ends. */
    const int flip = t->flip;
    uint32_t px;
    do
    {
        if (((xpos - x) & 0x1ff) == 1)
            break;
        a = (uint16_t)(flip ? a - 1 : a + 1);
        const uint32_t w = S18_SPR_WORD(a);
        px = flip ? ((w & 0x000f) << 12) | ((w & 0x00f0) << 4) | ((w & 0x0f00) >> 4) | (w >> 12) : w;
        const unsigned sx = (unsigned)(x - 184);
        if ((xacc & 0x3f) + 4 * hzoom < 0x40 && sx <= S18_W - 4)
        {
            /* none of the four left out */
            uint16_t *o = &row_spr[sx];
#define S18_SPR(k)                                                                                                     \
    {                                                                                                                  \
        const uint32_t c = (px >> (12 - 4 * (k))) & 0xf;                                                                \
        if (c != 0 && c != 15)                                                                                         \
            o[k] = (uint16_t)(colpri | c);                                                                             \
    }
            S18_SPR(0); S18_SPR(1); S18_SPR(2); S18_SPR(3);
#undef S18_SPR
            xacc = (xacc & 0x3f) + 4 * hzoom;
            x += 4;
            continue;
        }
        for (int sh = 12; sh >= 0; sh -= 4)
        {
            xacc = (xacc & 0x3f) + hzoom;
            if (xacc >= 0x40)
                continue;
            const uint32_t c = (px >> sh) & 0xf;
            const unsigned kx = (unsigned)(x - 184);
            if (kx < S18_W && c != 0 && c != 15)
                row_spr[kx] = (uint16_t)(colpri | c);
            x++;
        }
    } while ((px & 0xf) != 15);
    int x0 = xpos - 184, x1 = x - 184;
    if (x0 < 0)
        x0 = 0;
    if (x1 > S18_W)
        x1 = S18_W;
    if (x0 < x1)
        add_span(x0, x1);
}

/* The sprites' rows for screen line y, into row_spr (0xffff where none),
 * and the span they cover, [spr_x0, spr_x1): every sprite in the list
 * stepped to y (their rows above are passed, not drawn). Those on the line
 * are kept until the line where one starts or ends. */
static void S18_HOT(sprites_find)(int y)
{
    int to = S18_H, n = 0;
    for (int i = 0; i < nspr; i++)
    {
        const int top = spr[i].top, bottom = spr[i].bottom;
        if (y >= bottom)
            continue;
        if (y < top)
        {
            if (top < to)
                to = top;
            continue;
        }
        if (bottom < to)
            to = bottom;
        on_line[n++] = (uint8_t)i;
    }
    n_on_line = n;
    on_line_from = y;
    on_line_to = to;
}

static void S18_HOT(sprites_line)(int y)
{
    spr_x0 = S18_W;
    spr_x1 = 0;
    nspans = 0;
    spans_coarse = 0;
    if (y < on_line_from || y >= on_line_to)
        sprites_find(y);
    for (int i = 0; i < n_on_line; i++)
    {
        spr_t *t = &spr[on_line[i]];
        while (t->y <= y)
        {
            /* advance a row; the vertical zoom's carry skips one more */
            t->addr = (uint16_t)(t->addr + t->pitch);
            t->zacc = (uint8_t)(t->zacc + t->vzoom);
            if (t->zacc & 0x20)
            {
                t->addr = (uint16_t)(t->addr + t->pitch);
                t->zacc &= 0x1f;
            }
            if (t->y == y)
                sprite_row(t, t->addr);
            t->y++;
        }
    }
}

/* ---------------------------------------------------------------------------
 * The tilemaps
 * ------------------------------------------------------------------------ */

#if S18_TILE_SRAM_TEST
/* measuring: 128 tiles in SRAM stand for all (a wrong picture), to see what
 * the reads from PSRAM cost */
static uint32_t S18_RAM_DATA test_tiles[128 * 8];
#define TILE_GFX ((const uint32_t *)test_tiles)
#define TILE_CODE(code) ((code) & 127u)
#else
#define TILE_GFX ((const uint32_t *)m.part[S18_P_TILES])
#define TILE_CODE(code) (code)
#endif

/* A bit per tile, set when it has no pixel (pen 0 on all its rows): such a
 * tile is skipped without reading it from PSRAM, which the text layer and
 * the foreground are mostly made of. Tiles past this many count as having
 * pixels. */
#define S18_MAX_TILES 32768
static uint32_t S18_RAM_DATA tile_empty[S18_MAX_TILES / 32];

void s18_video_scan_tiles(void)
{
#if S18_TILE_SRAM_TEST
    memcpy(test_tiles, m.part[S18_P_TILES] + 32 * 0x400, sizeof(test_tiles));
#endif
    const uint32_t *gfx = (const uint32_t *)m.part[S18_P_TILES];
    uint32_t n = m.part_size[S18_P_TILES] / 32;
    if (n > S18_MAX_TILES)
        n = S18_MAX_TILES;
    memset(tile_empty, 0, sizeof(tile_empty));
    if (!gfx)
        return;
    for (uint32_t t = 0; t < n; t++)
    {
        uint32_t any = 0;
        for (int r = 0; r < 8; r++)
            any |= gfx[t * 8 + r];
        if (!any)
            tile_empty[t >> 5] |= 1u << (t & 31);
    }
}

static inline int tile_is_empty(uint32_t code)
{
    return code < S18_MAX_TILES && ((tile_empty[code >> 5] >> (code & 31)) & 1);
}

/* which of the text layer's 28 rows show a tile (text_row's tiles) */
static void S18_HOT(text_rows_scan)(void)
{
    const uint32_t bank = m.tile_base[0];
    uint32_t rows = 0;
    /* one tile over half of it or more, as a flash? */
    uint16_t fill = m.textram[8 * 64 + 24 + 16];
    if (tile_is_empty(TILE_CODE(bank + (fill & 0x1ff))))
        fill = 0;
    int n = 0;
    for (int r = 0; r < S18_H / 8 && fill; r++)
        for (int c = 0; c < S18_W / 8; c++)
            n += m.textram[r * 64 + 24 + c] == fill;
    if (n < (S18_H / 8) * (S18_W / 8) / 2)
        fill = 0;
    text_cells = s18_guard_text(m.textram, fill);
    for (int r = 0; r < S18_H / 8; r++)
    {
        const uint16_t *row = &text_cells[r * 64 + 24];
        for (int c = 0; c < S18_W / 8; c++)
            if (!tile_is_empty(TILE_CODE(bank + (row[c] & 0x1ff))))
            {
                rows |= 1u << r;
                break;
            }
    }
    text_rows = rows;
}

/* The VDP's line when the layer being drawn lies under it, or NULL: a tile
 * with all its pixels covered is not drawn. */
static const uint8_t *cover;

static inline int covered(const uint8_t *c, int x)
{
    return c && s18_all4(S18_WORD(c + x)) && s18_all4(S18_WORD(c + x + 4));
}

/* pixels [x0, x1) of screen row y of a scrolling layer with these scroll
 * values (MAME's draw_virtual_tilemap), into d; opaque: the background;
 * pri: the priorities to mark, or 0 */
static void S18_HOT(layer_span)(uint16_t *d, int x0, int x1, int y, uint16_t pages, int xscroll, int yscroll,
                                int opaque, int pri, int lmark)
{
    const uint32_t *gfx = TILE_GFX;
    const int vy = (y + yscroll) & 511;
    const int qy = (vy >> 8) << 1;
    const uint16_t *rowbase[2];
    for (int qx = 0; qx < 2; qx++)
    {
        const int page = (pages >> (4 * (qy | qx))) & 15;
        rowbase[qx] = &m.tileram[page * 0x800 + ((vy & 255) >> 3) * 64];
    }
    const int ty = vy & 7;
    int vx = (x0 + xscroll) & 1023;
    int x = x0;
    /* System 18: 8 banks of 1024 tiles (MAME's tilemap_16b_tile_info with
     * numbanks 8) */
    const uint32_t *const banks = m.tile_base;
    const uint32_t *grow = gfx + ty; /* row ty of tile 0 */
    const uint8_t *const over = cover;
    uint32_t blank = 0x10000; /* the last entry seen of a tile without pixels: mostly the same */
    while (x < x1)
    {
        if ((vx & 7) == 0 && x + 8 <= x1)
        {
            /* a run of whole tiles, up to the end of the span or of the page */
            int run = (x1 - x) >> 3;
            const int toend = (512 - (vx & 511)) >> 3;
            if (run > toend)
                run = toend;
            const uint16_t *tp = &rowbase[vx >> 9][(vx & 511) >> 3];
            uint16_t *o = d + x;
            const int xe = x + 8 * run;
            if (opaque)
            {
                for (int xx = x; xx < xe; xx += 8, o += 8)
                {
                    const uint32_t data = *tp++;
                    if (covered(over, xx))
                        continue;
                    const uint32_t code = TILE_CODE(banks[(data >> 10) & 7] | (data & 0x3ff));
                    const uint32_t px = grow[code * 8];
                    const uint16_t *pal = &pal16[(data >> 3) & 0x3f8];
#define S18_OPQ(k) o[k] = pal[(px >> (4 * (k))) & 7]
                    S18_OPQ(0); S18_OPQ(1); S18_OPQ(2); S18_OPQ(3);
                    S18_OPQ(4); S18_OPQ(5); S18_OPQ(6); S18_OPQ(7);
#undef S18_OPQ
                    if (pri && xx < spr_x1 && xx + 8 > spr_x0)
                    {
                        const uint8_t mark = (data & 0x8000) ? 2 : 1;
                        uint8_t *rp = &row_pri[xx];
#define S18_OPM(k) rp[k] = ((px >> (4 * (k))) & 7) ? mark : 0
                        S18_OPM(0); S18_OPM(1); S18_OPM(2); S18_OPM(3);
                        S18_OPM(4); S18_OPM(5); S18_OPM(6); S18_OPM(7);
#undef S18_OPM
                    }
                }
            }
            else
            {
                for (int xx = x; xx < xe; xx += 8, o += 8)
                {
                    const uint32_t data = *tp++;
                    if (data == blank || covered(over, xx))
                        continue;
                    const uint32_t code = TILE_CODE(banks[(data >> 10) & 7] | (data & 0x3ff));
                    if (tile_is_empty(code))
                    {
                        blank = data;
                        continue;
                    }
                    const uint32_t px = grow[code * 8];
                    if (!px)
                        continue;
                    const uint16_t *pal = &pal16[(data >> 3) & 0x3f8];
                    const int whole = ((px - 0x11111111u) & ~px & 0x88888888u) == 0; /* no pen 0 (pens are 0-7) */
                    const int marks = pri && xx < spr_x1 && xx + 8 > spr_x0;
                    if (marks && whole)
                    {
                        const uint32_t mark = (uint32_t)((data & 0x8000) ? 2 * lmark : lmark) * 0x01010101u;
                        S18_WORD(&row_pri[xx]) |= mark;
                        S18_WORD(&row_pri[xx + 4]) |= mark;
                    }
                    if (marks && !whole)
                    {
                        const uint8_t mark = (uint8_t)((data & 0x8000) ? 2 * lmark : lmark);
                        uint8_t *rp = &row_pri[xx];
#define S18_TRM(k)                                                                                                     \
    {                                                                                                                  \
        const uint32_t c = (px >> (4 * (k))) & 7;                                                                      \
        if (c)                                                                                                         \
        {                                                                                                              \
            o[k] = pal[c];                                                                                             \
            rp[k] |= mark;                                                                                             \
        }                                                                                                              \
    }
                        S18_TRM(0); S18_TRM(1); S18_TRM(2); S18_TRM(3);
                        S18_TRM(4); S18_TRM(5); S18_TRM(6); S18_TRM(7);
#undef S18_TRM
                    }
                    else if (whole)
                    {
#define S18_TRS(k) o[k] = pal[(px >> (4 * (k))) & 7]
                        S18_TRS(0); S18_TRS(1); S18_TRS(2); S18_TRS(3);
                        S18_TRS(4); S18_TRS(5); S18_TRS(6); S18_TRS(7);
#undef S18_TRS
                    }
                    else
                    {
#define S18_TRN(k)                                                                                                     \
    {                                                                                                                  \
        const uint32_t c = (px >> (4 * (k))) & 7;                                                                      \
        if (c)                                                                                                         \
            o[k] = pal[c];                                                                                             \
    }
                        S18_TRN(0); S18_TRN(1); S18_TRN(2); S18_TRN(3);
                        S18_TRN(4); S18_TRN(5); S18_TRN(6); S18_TRN(7);
#undef S18_TRN
                    }
                }
            }
            x = xe;
            vx = (vx + 8 * run) & 1023;
            continue;
        }
        const int px0 = vx & 7;
        int n = 8 - px0;
        if (n > x1 - x)
            n = x1 - x;
        const uint16_t data = rowbase[vx >> 9][(vx & 511) >> 3];
        const uint32_t code = TILE_CODE(banks[(data >> 10) & 7] | (data & 0x3ff));
        const uint16_t *pal = &pal16[((data >> 6) & 0x7f) << 3];
        uint16_t *o = d + x;
        if (tile_is_empty(code))
        {
            if (opaque)
            {
                const uint16_t c0 = pal[0];
                for (int k = 0; k < n; k++)
                    o[k] = c0;
                if (pri && x < spr_x1 && x + n > spr_x0)
                    for (int k = 0; k < n; k++)
                        row_pri[x + k] = 0;
            }
            x += n;
            vx = (vx + n) & 1023;
            continue;
        }
        uint32_t px = gfx[code * 8 + (uint32_t)ty] >> (4 * px0);
        if (opaque)
        {
            for (int k = 0; k < n; k++, px >>= 4)
                o[k] = pal[px & 7];
            if (pri && x < spr_x1 && x + n > spr_x0)
            {
                const uint8_t mark = (data & 0x8000) ? 2 : 1;
                px = gfx[code * 8 + (uint32_t)ty] >> (4 * px0);
                for (int k = 0; k < n; k++, px >>= 4)
                    row_pri[x + k] = (px & 7) ? mark : 0;
            }
        }
        else if (px)
        {
            for (int k = 0; k < n; k++, px >>= 4)
                if (px & 7)
                    o[k] = pal[px & 7];
            if (pri && x < spr_x1 && x + n > spr_x0)
            {
                const uint8_t mark = (uint8_t)((data & 0x8000) ? 2 * lmark : lmark);
                px = gfx[code * 8 + (uint32_t)ty] >> (4 * px0);
                for (int k = 0; k < n; k++, px >>= 4)
                    if (px & 7)
                        row_pri[x + k] |= mark;
            }
        }
        x += n;
        vx = (vx + n) & 1023;
    }
}

/* MAME's tilemap_16b_draw_layer for screen row y: which 0 the foreground,
 * 1 the background */
static void S18_HOT(layer_row)(uint16_t *d, int which, int y, int pri, int opaque, int lmark)
{
    const uint16_t xscroll = m.latched_xscroll[which];
    const uint16_t yscroll = m.latched_yscroll[which];
    const uint16_t pages = page[which];
    const uint16_t rowscroll = m.textram[0xf80 / 2 + 0x40 / 2 * which + y / 8];
    uint16_t effx = (xscroll & 0x8000) ? rowscroll : xscroll;
    uint16_t effpages = pages;
    int alt = (rowscroll & 0x8000) != 0;
    if (alt)
    {
        effx = m.latched_xscroll[which + 2];
        effpages = page[which + 2];
    }
    const int sx = (0xc0 - effx) & 0x3ff;
    if (yscroll & 0x8000)
    {
        /* column scroll: a Y per 16 pixels, the columns starting at -8;
         * those beside each other with the same Y at once */
        const uint16_t *const ys = &m.textram[0xf16 / 2 + 0x40 / 2 * which];
        int from = 0, effy = -1;
        for (int c = 0; c <= S18_W / 16; c++)
        {
            const int cy = (alt ? m.latched_yscroll[which + 2] : ys[c]) & 0x1ff;
            const int x = c ? c * 16 - 8 : 0;
            if (cy != effy && x > from)
            {
                layer_span(d, from, x, y, effpages, sx, effy, opaque, pri, lmark);
                from = x;
            }
            effy = cy;
        }
        layer_span(d, from, S18_W, y, effpages, sx, effy, opaque, pri, lmark);
    }
    else
    {
        const int effy = alt ? m.latched_yscroll[which + 2] : yscroll;
        layer_span(d, 0, S18_W, y, effpages, sx, effy & 0x1ff, opaque, pri, lmark);
    }
}

/* the text layer: 64x28 tiles shown from column 24 */
static void S18_HOT(text_row)(uint16_t *d, int y, int pri)
{
    if (!((text_rows >> (y >> 3)) & 1))
        return;
    const uint32_t *gfx = TILE_GFX;
    const uint16_t *row = &text_cells[(y >> 3) * 64 + 24];
    const int ty = y & 7;
    const uint32_t bank = m.tile_base[0];
    uint32_t blank = 0x10000; /* as in layer_span */
    for (int c = 0; c < S18_W / 8; c++)
    {
        const uint16_t data = row[c];
        if (data == blank)
            continue;
        const uint32_t code = TILE_CODE(bank + (data & 0x1ff));
        if (tile_is_empty(code))
        {
            blank = data;
            continue;
        }
        uint32_t px = gfx[code * 8 + (uint32_t)ty];
        if (!px)
            continue;
        const uint16_t *pal = &pal16[((data >> 9) & 7) << 3];
        uint16_t *o = d + c * 8;
        if (pri && c * 8 < spr_x1 && c * 8 + 8 > spr_x0)
        {
            const uint8_t mark = (data & 0x8000) ? 8 : 4;
            uint8_t *rp = &row_pri[c * 8];
#define S18_TXM(k)                                                                                                     \
    {                                                                                                                  \
        const uint32_t p = (px >> (4 * (k))) & 7;                                                                      \
        if (p)                                                                                                         \
        {                                                                                                              \
            o[k] = pal[p];                                                                                             \
            rp[k] |= mark;                                                                                             \
        }                                                                                                              \
    }
            S18_TXM(0); S18_TXM(1); S18_TXM(2); S18_TXM(3);
            S18_TXM(4); S18_TXM(5); S18_TXM(6); S18_TXM(7);
#undef S18_TXM
        }
        else
        {
#define S18_TXN(k)                                                                                                     \
    {                                                                                                                  \
        const uint32_t p = (px >> (4 * (k))) & 7;                                                                      \
        if (p)                                                                                                         \
            o[k] = pal[p];                                                                                             \
    }
            S18_TXN(0); S18_TXN(1); S18_TXN(2); S18_TXN(3);
            S18_TXN(4); S18_TXN(5); S18_TXN(6); S18_TXN(7);
#undef S18_TXN
        }
    }
}

/* ---------------------------------------------------------------------------
 * The VDP layer
 * ------------------------------------------------------------------------ */

/* MAME's sega315_5313_palette, normal: the levels of a 3-bit component
 * (doubled), as RGB555 */
static void vdp_palette(void)
{
    static const uint8_t level[15] = {0, 29, 52, 70, 87, 101, 116, 130, 144, 158, 172, 187, 206, 228, 255};
    for (int i = 0; i < 64; i++)
    {
        const uint16_t c = s18_vdp_cram[i]; /* 0000BBB0GGG0RRR0 */
        const uint16_t v = rgb555(level[((c >> 1) & 7) << 1], level[((c >> 5) & 7) << 1], level[((c >> 9) & 7) << 1]);
        vdp_pal[i] = s18_guard_hold(S18_HOLD_CRAM + i, v);
    }
    s18_vdp_cram_dirty = 0;
}

/* MAME's draw_vdp: the VDP's pixels over the row, marking their priority.
 * Of a pixel's marks only the highest counts (see the sprites in
 * s18_render_rows), and vdppri is not below those of the layers under the
 * VDP: so it replaces them. solid: no pixel is 0. */
static void S18_HOT(vdp_mix)(uint16_t *d, int mark, uint8_t vdppri, int solid)
{
    const uint8_t *const line = s18_vdp_pixels;
    for (int x = 0; x < S18_W; x += 4)
    {
        const uint32_t v = *(const uint32_t *)(line + x);
        if (!v)
            continue;
#define S18_VDP(k) vdp_pal[(v >> (8 * (k))) & 0xff]
        if (solid || s18_all4(v))
        {
            *(uint32_t *)(d + x) = S18_VDP(0) | ((uint32_t)S18_VDP(1) << 16);
            *(uint32_t *)(d + x + 2) = S18_VDP(2) | ((uint32_t)S18_VDP(3) << 16);
            continue;
        }
        if (v & 0xff)
            d[x] = S18_VDP(0);
        if (v & 0xff00)
            d[x + 1] = S18_VDP(1);
        if (v & 0xff0000)
            d[x + 2] = S18_VDP(2);
        if (v >> 24)
            d[x + 3] = S18_VDP(3);
#undef S18_VDP
    }
    if (mark)
        for (int x = spr_x0 & ~3; x < spr_x1; x += 4)
        {
            uint32_t *const rp = (uint32_t *)&row_pri[x];
            *rp = s18_over4(vdppri * 0x01010101u, *(const uint32_t *)(line + x), *rp);
        }
}

/* a pixel's shadow or highlight (bit 15: its colour's) */
static inline uint16_t S18_HOT(effect)(uint16_t p)
{
    const uint8_t *e = eff5[p >> 15];
    return (uint16_t)((e[(p >> 10) & 31] << 10) | (e[(p >> 5) & 31] << 5) | e[p & 31]);
}

/* a sprites' pixel s (or 0xffff) over d, if its priority p is above the
 * marks there: (1 << p) > marks */
static inline void sprite_pixel(uint16_t *d, uint32_t s, uint32_t marks)
{
    if (s == 0xffff || (marks >> ((s >> 10) & 3)))
        return;
    if ((s & 0x03f0) == 0x03f0)
        *d = effect(*d);
    else
        *d = pal16[0x400 | (s & 0x3ff)];
}

void S18_HOT(s18_render_rows)(uint16_t *fb, int stride, int y0, int y1)
{
    if (m.set < 0)
        return;
    if (y1 > S18_H)
        y1 = S18_H;
    if (y0 >= y1)
        return;
    S18_PROF_START(t0);
    const int vm = s18_video_mask;
    for (int y = y0; y < y1; y++)
    {
        uint16_t *d = fb + (y - y0) * stride;
        /* the sprites step on every line, as the chip does */
        S18_PROF_START(t2);
        sprites_line(y);
        if (!(vm & 8))
        {
            for (int x = spr_x0; x < spr_x1; x++)
                row_spr[x] = 0xffff;
            spr_x0 = S18_W;
            spr_x1 = 0;
        }
        S18_PROF_ADD(6, t2);
        if (!m.display_enable)
        {
            for (int x = 0; x < S18_W; x++)
                d[x] = 0;
            for (int x = spr_x0; x < spr_x1; x++)
                row_spr[x] = 0xffff;
            continue;
        }
        const int pri = spr_x0 < spr_x1;
        /* the VDP's line, if it shows anything: drawn at the mixing
         * latch's slot (MAME's segas18_state::screen_update) */
        S18_PROF_START(t6);
        const int vdp = m.vdp_enable && (vm & 16) ? s18_vdp_line(y) : 0;
        S18_PROF_ADD(13, t6);
        const int vdplayer = (m.vdp_mixing >> 1) & 3;
        const uint8_t vdppri = (uint8_t)((m.vdp_mixing & 1) ? 1 << vdplayer : 0);
        S18_PROF_START(t1);
        /* What the VDP covers is not drawn, when the sprites do not need its
         * marks (over the background it gets them when it is drawn again).
         * Not at all under a whole line of it. */
        const int hides = vdp && (!pri || vdppri || vdplayer == 0);
        cover = hides ? s18_vdp_pixels : NULL;
        const int under = hides && vdp == 2 ? vdplayer : -1; /* the layers up to this slot */
        if (under >= 0)
            ;
        else if (vm & 4)
            layer_row(d, 1, y, pri, 1, 1);
        else
        {
            for (int x = 0; x < S18_W; x++)
            {
                d[x] = 0;
                row_pri[x] = 0;
            }
        }
        if (vdp && vdplayer == 0)
        {
            /* under the background's drawn pixels: the background again,
             * transparent, over the VDP */
            vdp_mix(d, pri && hides, vdppri, vdp == 2);
            cover = NULL;
            if (vm & 4)
                layer_row(d, 1, y, pri, 0, 1);
        }
        if (vdp && vdplayer == 1)
        {
            vdp_mix(d, pri && hides, vdppri, vdp == 2);
            cover = NULL;
        }
        S18_PROF_ADD(9, t1);
        S18_PROF_START(t4);
        if ((vm & 2) && under < 2)
            layer_row(d, 0, y, pri, 0, 2);
        if (vdp && vdplayer == 2)
        {
            vdp_mix(d, pri && hides, vdppri, vdp == 2);
            cover = NULL;
        }
        S18_PROF_ADD(8, t4);
        S18_PROF_START(t5);
        if ((vm & 1) && under < 3)
            text_row(d, y, pri);
        if (vdp && vdplayer == 3)
            vdp_mix(d, pri && hides, vdppri, vdp == 2);
        S18_PROF_ADD(10, t5);
        S18_PROF_ADD(5, t1);
        S18_PROF_START(t3);
        const int ns = spans_coarse ? 1 : nspans;
        for (int i = 0; i < ns; i++)
        {
            const int xa = spans_coarse ? spr_x0 : span_a[i], xb = spans_coarse ? spr_x1 : span_b[i];
            /* by twos, to pass quickly where there is none */
            for (int x = xa & ~1; x < xb; x += 2)
            {
                uint32_t *const two = (uint32_t *)&row_spr[x];
                const uint32_t w = *two;
                if (w == 0xffffffffu)
                    continue;
                *two = 0xffffffffu;
                sprite_pixel(d + x, w & 0xffff, row_pri[x]);
                sprite_pixel(d + x + 1, w >> 16, row_pri[x + 1]);
            }
        }
        S18_PROF_ADD(6, t3);
        if (m.controls == S18_CTL_GUN)
            s18_controls_row(d, y);
    }
    S18_PROF_ADD(4, t0);
}
