/*
 * The 315-5313 VDP of System 18 (the Mega Drive's), its memory side: the
 * data and control ports, the registers, VRAM, CRAM and VSRAM. After MAME's
 * devices/video/315_5313.cpp (license BSD-3-Clause, David Haywood).
 *
 * What System 18 uses of it: its interrupts are not wired (MAME's
 * vdp_*_callback_s18 do nothing), and Moonwalker never starts a DMA (the
 * host's phase 1 log: 0 commands with CD5 over 5000 frames), so neither is
 * emulated. The layer itself is drawn by the renderer (phase 2, from
 * gwenesis' line renderer); this file only keeps the memory it reads.
 *
 * VRAM (64 KB) is allocated once from the slow allocator (PSRAM on the
 * board, Frank: PSRAM wherever possible), the rest is small.
 */
#include "s18_internal.h"
#include "s18_vdp.h"

uint8_t *s18_vdp_vram;    /* 64 KB, bytes in the VDP's (big-endian) order */
uint16_t s18_vdp_cram[64]; /* 9-bit colours, 0000BBB0GGG0RRR0 */
uint16_t s18_vdp_vsram[64];
uint8_t s18_vdp_regs[24];
/* MAME's internal copy of the sprite table's first two words per sprite:
 * written along with VRAM inside the table, not refreshed when the table
 * moves. Read per sprite per line, so small and in SRAM. */
static uint16_t S18_RAM_DATA sat[0x200];
/* set by a CRAM write, cleared by the renderer when it converts the colours */
uint8_t s18_vdp_cram_dirty = 1;

/* The non-zero bytes of each 32-byte pattern of VRAM (0-32), kept by every
 * VRAM write. The renderer skips a plane's line when every name table entry
 * of the rows it reads points at a blank pattern: such a line draws
 * nothing. Whether a 128-byte block of entries is blank is kept per block
 * (blkres, valid while blkgen is patgen): a write to the block forgets it,
 * and so does any pattern turning blank or not blank (patgen moves on), so
 * VRAM (PSRAM on the board) is read for it only after such a change. */
static uint8_t S18_RAM_DATA __attribute__((aligned(4))) patnz[2048];
static uint16_t S18_RAM_DATA blkgen[512];
static uint8_t S18_RAM_DATA blkres[512];
static uint16_t patgen = 1;

/* the command: code CD5-CD0, address, and the first word of two seen */
static uint8_t code;
static uint16_t address;
static uint8_t pending;

/* phase 1 diagnostics: DMA commands seen */
uint32_t s18_dbg_vdp_dma;

int s18_vdp_alloc(s18_alloc_fn slow)
{
    if (!s18_vdp_vram)
        s18_vdp_vram = slow ? (uint8_t *)slow(0x10000) : NULL;
    return s18_vdp_vram != NULL;
}

void s18_vdp_reset(void)
{
    if (s18_vdp_vram)
        memset(s18_vdp_vram, 0, 0x10000);
    memset(s18_vdp_cram, 0, sizeof(s18_vdp_cram));
    memset(s18_vdp_vsram, 0, sizeof(s18_vdp_vsram));
    memset(s18_vdp_regs, 0, sizeof(s18_vdp_regs));
    memset(sat, 0, sizeof(sat));
    memset(patnz, 0, sizeof(patnz));
    memset(blkgen, 0, sizeof(blkgen));
    patgen = 1;
    s18_vdp_cram_dirty = 1;
    code = 0;
    address = 0;
    pending = 0;
}

static void data_write(unsigned v)
{
    pending = 0;
    switch (code & 0x0f)
    {
    case 0x1: /* VRAM: an odd address swaps the bytes */
        if (s18_vdp_vram)
        {
            if (address & 1)
                v = ((v & 0xff) << 8) | (v >> 8);
            const unsigned a = address & 0xfffe;
            const unsigned n = (unsigned)(s18_vdp_vram[a] != 0) + (s18_vdp_vram[a + 1] != 0);
            s18_vdp_vram[a] = (uint8_t)(v >> 8);
            s18_vdp_vram[a + 1] = (uint8_t)v;
            const unsigned was = patnz[a >> 5];
            patnz[a >> 5] = (uint8_t)(was - n + ((v >> 8) != 0) + ((v & 0xff) != 0));
            blkgen[a >> 7] = 0;
            if (!was != !patnz[a >> 5] && ++patgen == 0)
            {
                /* the generation wrapped: forget every block */
                memset(blkgen, 0, sizeof(blkgen));
                patgen = 1;
            }
            /* the sprite table's internal copy */
            const unsigned h40 = s18_vdp_regs[12] & 1;
            const unsigned sbase = h40 ? (s18_vdp_regs[5] & 0x7eu) << 9 : (s18_vdp_regs[5] & 0x7fu) << 9;
            const unsigned ssize = h40 ? 0x400 : 0x200;
            if (address >= sbase && address < sbase + ssize)
                sat[(address & (ssize - 1)) >> 1] = (uint16_t)v;
        }
        break;
    case 0x3: /* CRAM */
        s18_vdp_cram[(address >> 1) & 0x3f] = (uint16_t)(v & 0x0eee);
        s18_vdp_cram_dirty = 1;
        break;
    case 0x5: /* VSRAM: 64 words, as MAME keeps them (the chip has 40) */
        s18_vdp_vsram[(address >> 1) & 0x3f] = (uint16_t)(v & 0x07ff);
        break;
    }
    address = (uint16_t)(address + s18_vdp_regs[15]);
}

static unsigned data_read(void)
{
    unsigned v = 0;
    pending = 0;
    switch (code & 0x0f)
    {
    case 0x0: /* VRAM */
        if (s18_vdp_vram)
            v = ((unsigned)s18_vdp_vram[address & 0xfffe] << 8) | s18_vdp_vram[(address & 0xfffe) + 1];
        break;
    case 0x4: /* VSRAM */
        v = s18_vdp_vsram[(address >> 1) & 0x3f];
        break;
    case 0x8: /* CRAM */
        v = s18_vdp_cram[(address >> 1) & 0x3f];
        break;
    }
    address = (uint16_t)(address + s18_vdp_regs[15]);
    return v;
}

static void control_write(unsigned v)
{
    if (pending)
    {
        /* the second word: CD5-CD2 and A15-A14 */
        code = (uint8_t)((code & 0x03) | ((v >> 2) & 0x3c));
        address = (uint16_t)((address & 0x3fff) | ((v & 3) << 14));
        pending = 0;
        if (code & 0x20)
            s18_dbg_vdp_dma++; /* a DMA: not emulated (Moonwalker never starts one) */
        return;
    }
    if ((v & 0xc000) == 0x8000)
    {
        /* a register */
        const unsigned r = (v >> 8) & 0x1f;
        if (r < 24)
            s18_vdp_regs[r] = (uint8_t)v;
        return;
    }
    /* the first word: CD1-CD0 and A13-A0 */
    code = (uint8_t)((code & 0x3c) | ((v >> 14) & 3));
    address = (uint16_t)((address & 0xc000) | (v & 0x3fff));
    pending = 1;
}

/* reg: the word of the 16-byte region; mask: the byte lanes written (a byte
 * comes on both lanes) */
void s18_vdp_write(unsigned reg, unsigned v, unsigned mask)
{
    if (mask != 0xffff)
    {
        const unsigned b = (mask == 0xff00) ? (v >> 8) & 0xff : v & 0xff;
        v = (b << 8) | b;
    }
    switch (reg & 7)
    {
    case 0:
    case 1:
        data_write(v);
        break;
    case 2:
    case 3:
        control_write(v);
        break;
    }
}

unsigned s18_vdp_read(unsigned reg, int vblank, unsigned line)
{
    switch (reg & 7)
    {
    case 0:
    case 1:
        return data_read();
    case 2:
    case 3:
        pending = 0;
        /* FIFO empty, and the vblank flag */
        return 0x3600u | (vblank ? 0x0008u : 0);
    case 4:
    case 5:
        return (line & 0xff) << 8;
    }
    return 0;
}

/* ---------------------------------------------------------------------------
 * The layer, a line at a time: MAME's render_spriteline_to_spritebuffer,
 * render_videoline_to_videobuffer and render_videobuffer_to_screenbuffer
 * without shadow/highlight (Moonwalker leaves it off) and without
 * interlace. MAME draws the planes in blocks of 16 pixels, a partial tile,
 * a whole one and a partial one, each block with its own vertical scroll in
 * 2-cell mode; this does the same, so the scroll quirks match.
 *
 * Per pixel the layers come in MAME's order: plane B's low tiles, plane A's
 * (or the window's) low tiles over them, the low sprites, the high tiles
 * (A over B), the high sprites. Sprites: the first one in the list wins a
 * pixel.
 * ------------------------------------------------------------------------ */

/* the line's low layers, high tiles and sprites (pen | colour << 4, the
 * sprites with 0x40 low or 0x80 high); written and read per pixel */
static uint8_t S18_RAM_DATA lo[S18_W], hi[S18_W], spr[S18_W];

static inline unsigned vram_word(unsigned waddr)
{
    waddr &= 0x7fff;
    return ((unsigned)s18_vdp_vram[waddr * 2] << 8) | s18_vdp_vram[waddr * 2 + 1];
}

/* a pattern's row: 8 pens of 4 bits, the leftmost in the top nibble */
static inline uint32_t pattern_row(unsigned code, unsigned row)
{
    const uint8_t *p = &s18_vdp_vram[((code & 0x7ffu) << 5) | (row << 2)];
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* pixels p0..p1-1 of a name table entry's tile row vrow (0-7, before the
 * flip) to dpos on */
static void S18_HOT(tile_pixels)(unsigned t, unsigned vrow, int p0, int p1, int dpos)
{
    if (p0 >= p1)
        return;
    const unsigned row = (t & 0x1000) ? 7 - vrow : vrow;
    const uint32_t w = pattern_row(t, row);
    if (!w)
        return;
    const uint8_t col = (uint8_t)((t >> 9) & 0x30);
    uint8_t *d = (t & 0x8000) ? hi : lo;
    for (int i = p0; i < p1; i++, dpos++)
    {
        const unsigned sh = (t & 0x0800) ? 4u * (unsigned)i : 28u - 4u * (unsigned)i;
        const unsigned pen = (w >> sh) & 15;
        if (pen)
            d[dpos] = (uint8_t)(pen | col);
    }
}

/* MAME's get_vcolumn_tilebase + get_nametable + draw_tile for a plane */
static inline void plane_tile(unsigned base, int y, int vscroll, int vsize, int hsize, int hcolumn, int p0, int p1,
                              int dpos)
{
    const int vcolumn = (vscroll + y) & (vsize * 8 - 1);
    const unsigned tb = (base >> 1) + (unsigned)((vcolumn >> 3) * hsize) + (unsigned)hcolumn;
    tile_pixels(vram_word(tb), (unsigned)(vcolumn & 7), p0, p1, dpos);
}

/* plane A (which 0) or B (1), blocks c0..c1-1 of 16 pixels; bug: MAME's
 * window bug for plane A next to a left window */
static void S18_HOT(plane_line)(int which, unsigned base, int y, int hscroll, int c0, int c1, int vsize, int hsize,
                                int bug)
{
    const int vsmode = (s18_vdp_regs[11] >> 2) & 1;
    const int part = 8 - (hscroll & 7);
    const int hs3 = hscroll >> 3;
    const int hm = hsize - 1;
    for (int c = c0; c < c1; c++)
    {
        const int dpos = c * 16;
        int vs = s18_vdp_vsram[which];
        if (vsmode)
            vs = s18_vdp_vsram[(((hscroll & 0xf) ? c - 1 : c) * 2 + which) & 0x3f];
        const int bugged = bug && (hscroll & 0xf) && c <= c0;
        int hc = bugged ? (c * 2 + 1 - hs3) : (c * 2 - 1 - hs3);
        plane_tile(base, y, vs, vsize, hsize, hc & hm, part, 8, dpos);
        hc = (bugged && (hscroll & 0xf) >= 8) ? (c * 2 + 2 - hs3) : (c * 2 - hs3);
        plane_tile(base, y, vs, vsize, hsize, hc & hm, 0, 8, dpos + 8 - part);
        if (vsmode)
            vs = s18_vdp_vsram[(c * 2 + which) & 0x3f];
        plane_tile(base, y, vs, vsize, hsize, (c * 2 + 1 - hs3) & hm, 0, part, dpos + 16 - part);
    }
}

/* the sprites crossing line y, into spr[]: MAME's list walk, with its
 * sprite masking and its pixel limit */
static int S18_HOT(sprite_line)(int y, int width)
{
    const int h40 = s18_vdp_regs[12] & 1;
    int maxsprites = h40 ? 80 : 64;
    int maxpixels = h40 ? 320 : 256;
    const unsigned base = h40 ? (s18_vdp_regs[5] & 0x7eu) << 9 : (s18_vdp_regs[5] & 0x7fu) << 9;
    int mask = 0, any = 0;
    int n = 0;
    unsigned link;
    do
    {
        const unsigned w0 = sat[(n * 4) & 0x1ff], w1 = sat[(n * 4 + 1) & 0x1ff];
        const int ypos = (int)(w0 & 0x1ff) - 128;
        const int height = (int)((w1 >> 8) & 3) + 1;
        const int wdt = (int)((w1 >> 10) & 3) + 1;
        link = w1 & 0x7f;
        if (ypos <= y && ypos + height * 8 > y)
        {
            const int xpos = (int)(vram_word((base >> 1) + (unsigned)n * 4 + 3) & 0x1ff);
            const unsigned w2 = vram_word((base >> 1) + (unsigned)n * 4 + 2);
            if (xpos == 0)
                mask |= 1;
            if (xpos > 0 && xpos < 0x40)
                mask |= 2;
            if (mask == 3)
                return any;
            const unsigned addr = w2 & 0x7ff;
            const int xflip = (w2 >> 11) & 1, yflip = (w2 >> 12) & 1;
            const uint8_t attr = (uint8_t)(((w2 >> 9) & 0x30) | ((w2 & 0x8000) ? 0x80 : 0x40));
            int yline = y - ypos;
            int ytile = yline >> 3;
            yline &= 7;
            if (yflip)
            {
                ytile = height - ytile - 1;
                yline = 7 - yline;
            }
            for (int xt = 0; xt < wdt; xt++)
            {
                const int xtc = xflip ? wdt - xt - 1 : xt;
                const uint32_t pw = pattern_row((addr + (unsigned)(xtc * height + ytile)) & 0x7ff, (unsigned)yline);
                int xx = (xpos + xt * 8) & 0x1ff;
                for (int i = 0; i < 8; i++)
                {
                    const unsigned sh = xflip ? 4u * (unsigned)i : 28u - 4u * (unsigned)i;
                    const unsigned pen = (pw >> sh) & 15;
                    const int sx = xx - 128;
                    if (pen && sx >= 0 && sx < width && !spr[sx])
                    {
                        spr[sx] = (uint8_t)(pen | attr);
                        any = 1;
                    }
                    xx = (xx + 1) & 0x1ff;
                    if (--maxpixels == 0)
                        return any;
                }
            }
        }
        n = (int)link;
        maxsprites--;
    } while (maxsprites >= 0 && link != 0);
    return any;
}

/* Whether every name table entry in the 128-byte blocks over VRAM bytes
 * [start, start + len) (wrapping at 64 KB) points at a blank pattern. */
static int S18_HOT(vram_blank)(unsigned start, unsigned len)
{
#ifdef S18_VDP_NO_SKIP
    (void)start;
    (void)len;
    return 0; /* tests: every line drawn the long way */
#else
    const unsigned b0 = (start & 0xffff) >> 7, b1 = ((start + len - 1) & 0xffff) >> 7;
    for (unsigned b = b0;; b = (b + 1) & 511)
    {
        if (blkgen[b] != patgen)
        {
            const uint8_t *p = &s18_vdp_vram[b * 128];
            unsigned blank = 1;
            for (unsigned k = 0; k < 128; k += 2)
                if (patnz[(((unsigned)p[k] << 8) | p[k + 1]) & 0x7ff])
                {
                    blank = 0;
                    break;
                }
            blkres[b] = (uint8_t)blank;
            blkgen[b] = patgen;
        }
        if (!blkres[b])
            return 0;
        if (b == b1)
            return 1;
    }
#endif
}

/* Whether plane A (which 0) or B (1) reads only entries of blank patterns
 * on line y: the rows its blocks read (one, or one per 2-cell column in
 * that scroll mode), whole. Such a line draws nothing. */
static int S18_HOT(plane_zero)(int which, unsigned base, int y, int c0, int c1, int vsize, int hsize)
{
    const unsigned rowbytes = (unsigned)hsize * 2;
    if (!((s18_vdp_regs[11] >> 2) & 1))
    {
        const int vcolumn = (s18_vdp_vsram[which] + y) & (vsize * 8 - 1);
        return vram_blank(base + (unsigned)(vcolumn >> 3) * rowbytes, rowbytes);
    }
    /* a scroll value per 2-cell column: each block reads the rows of its
     * own column and of the one before (MAME's partial tile) */
    for (int c = c0 - 1; c < c1; c++)
    {
        const int vcolumn = (s18_vdp_vsram[(c * 2 + which) & 0x3f] + y) & (vsize * 8 - 1);
        if (!vram_blank(base + (unsigned)(vcolumn >> 3) * rowbytes, rowbytes))
            return 0;
    }
    return 1;
}

int S18_HOT(s18_vdp_line)(int y, uint8_t *out)
{
    const uint8_t *r = s18_vdp_regs;
    if (!s18_vdp_vram || !(r[1] & 0x40) || (r[0] & 1))
        return 0;
    const int h40 = r[12] & 1; /* RS1; RS0 (bit 7) does not change the width here */
    const int numcolumns = h40 ? 40 : 32;
    const int width = numcolumns * 8;

    static const uint8_t hs_tab[4] = {32, 64, 64, 128};
    int hsize, vsize;
    switch ((r[16] & 3) | ((r[16] >> 4) & 3) << 4)
    {
    case 0x00: hsize = 32; vsize = 32; break;
    case 0x01: hsize = 64; vsize = 32; break;
    case 0x03: hsize = 128; vsize = 32; break;
    case 0x10: hsize = 32; vsize = 64; break;
    case 0x11: hsize = 64; vsize = 64; break;
    case 0x13: hsize = 128; vsize = 32; break;
    case 0x20: hsize = 32; vsize = 64; break;
    case 0x21: hsize = 64; vsize = 64; break;
    case 0x23: hsize = 128; vsize = 64; break;
    case 0x30: hsize = 32; vsize = 128; break;
    case 0x31: hsize = 64; vsize = 64; break;
    case 0x33: hsize = 128; vsize = 128; break;
    default: hsize = hs_tab[r[16] & 3]; vsize = 1; break; /* hsize 2: MAME's 64 x 1 */
    }

    /* the window */
    const int window_hsize = h40 ? 64 : 32, window_vsize = 32;
    const unsigned base_w = h40 ? (r[3] & 0x3cu) << 10 : (r[3] & 0x3eu) << 10;
    int wc0, wc1, nc0, nc1, bug = 0;
    if (r[17] & 0x80)
    {
        wc0 = (r[17] & 0x1f) * 16;
        wc1 = width;
        if (wc0 > wc1)
            wc0 = wc1;
        nc0 = 0;
        nc1 = wc0;
    }
    else
    {
        wc0 = 0;
        wc1 = (r[17] & 0x1f) * 16;
        if (wc1 > width)
            wc1 = width;
        nc0 = wc1;
        nc1 = width;
        bug = wc1 != 0;
    }
    int wl0, wl1;
    if (r[18] & 0x80)
    {
        wl0 = (r[18] & 0x1f) * 8;
        wl1 = 224;
        if (wl0 > 224)
            wl0 = 224;
    }
    else
    {
        wl0 = 0;
        wl1 = (r[18] & 0x1f) * 8;
        if (wl1 > 224)
            wl1 = 224;
    }
    if (y >= wl0 && y < wl1)
    {
        wc0 = 0;
        wc1 = width;
        nc0 = nc1 = 0;
    }

    /* the planes and the window, unless they read only entries of blank
     * patterns: then only the sprites can draw */
    const unsigned base_a = (r[2] & 0x38u) << 10, base_b = (r[4] & 7u) << 13;
    const int draw_b = !plane_zero(1, base_b, y, 0, numcolumns / 2, vsize, hsize);
    const int draw_a = nc0 < nc1 && !plane_zero(0, base_a, y, nc0 / 16, nc1 / 16, vsize, hsize);
    const int draw_w = wc0 < wc1 && !vram_blank(base_w + (unsigned)((y & (window_vsize * 8 - 1)) >> 3) *
                                                             (unsigned)window_hsize * 2,
                                                         (unsigned)window_hsize * 2);
    memset(spr, 0, (size_t)width);
    if (!draw_a && !draw_b && !draw_w)
    {
        /* the sprites alone, over nothing */
        if (!sprite_line(y, width))
            return 0;
        for (int x = 0; x < width; x++)
            out[x] = spr[x] & 0x3f;
        if (width < S18_W)
            memset(out + width, 0, (size_t)(S18_W - width));
        return 1;
    }
    memset(lo, 0, (size_t)width);
    memset(hi, 0, (size_t)width);

    /* the horizontal scroll */
    const unsigned hsbase = (r[13] & 0x3fu) << 9; /* in words */
    unsigned hsoff = 0;
    switch (r[11] & 3)
    {
    case 1: hsoff = (unsigned)(y & 7) * 2; break;
    case 2: hsoff = (unsigned)(y & ~7) * 2; break;
    case 3: hsoff = (unsigned)y * 2; break;
    }
    const int hscroll_a = (int)vram_word(hsbase + hsoff), hscroll_b = (int)vram_word(hsbase + hsoff + 1);

    /* plane B, then plane A and the window */
    if (draw_b)
        plane_line(1, base_b, y, hscroll_b, 0, numcolumns / 2, vsize, hsize, 0);
    for (int c = draw_w ? wc0 / 16 : wc1 / 16; c < wc1 / 16; c++)
    {
        const int vcolumn = y & (window_vsize * 8 - 1);
        for (int k = 0; k < 2; k++)
        {
            const unsigned tb = (base_w >> 1) + (unsigned)((vcolumn >> 3) * window_hsize) +
                                (unsigned)((c * 2 + k) & (window_hsize - 1));
            tile_pixels(vram_word(tb), (unsigned)(vcolumn & 7), 0, 8, c * 16 + k * 8);
        }
    }
    if (draw_a)
        plane_line(0, base_a, y, hscroll_a, nc0 / 16, nc1 / 16, vsize, hsize, bug);
    sprite_line(y, width);

    /* the mix: low planes, low sprites, high tiles, high sprites */
    int any = 0;
    for (int x = 0; x < width; x++)
    {
        const uint8_t s = spr[x];
        uint8_t v = lo[x];
        if (s & 0x40)
            v = s & 0x3f;
        if (hi[x])
            v = hi[x];
        if (s & 0x80)
            v = s & 0x3f;
        out[x] = v;
        any |= v;
    }
    if (width < S18_W)
        memset(out + width, 0, (size_t)(S18_W - width));
    return any != 0;
}
