/*
 * Loading a set: the ROM files into the parts the machine runs from, after
 * MAME's sega/segas18.cpp (license BSD-3-Clause, Aaron Giles): its ROM
 * layouts and gfx_segas18.
 *
 *   - The 68000's program: a byte from each of two files in turn
 *     (ROM_LOAD16_BYTE), made 16-bit words in the host's byte order.
 *   - The tiles: MAME's gfx_8x8x3_planar, three bit planes, each a third of
 *     the region, a byte per row of 8 pixels, the leftmost in bit 7; pen bit
 *     2 in the last third. The core keeps a tile as 8 rows of 32 bits, 4 bits
 *     a pixel, the leftmost in the low nibble.
 *   - The sprites: 16-bit words, high byte first (ROM_REGION16_BE), made
 *     words in the host's byte order; 4 pixels a word, the leftmost in the
 *     top nibble, as the sprite chip reads them.
 *   - The sound CPU's region packed: only its 8 KB banks a ROM fills, then
 *     one bank of FF for the empty ones (s18_sound_bank_map); Moonwalker
 *     fills 896 KB of the 2 MB. The 8751's program as it is.
 *
 * The program, the tiles and the sprites are kept in banks, the ones that
 * hold the same once (s18_set_info_t's bank_map). Every file goes into place
 * a piece at a time as it is read, so a set needs no memory beyond its parts.
 */
#include "s18_internal.h"

typedef struct
{
    const s18_set_info_t *s;
    uint8_t *out[S18_P_COUNT];
    uint32_t size[S18_R_COUNT]; /* the variant's sizes of the regions */
    uint16_t sound_map[S18_SOUND_BANKS]; /* s18_sound_bank_map */
} load_ctx_t;

static inline uint32_t bank_of(const load_ctx_t *c, int kind, uint32_t b)
{
    const uint8_t *map = c->s->bank_map[kind];
    return map ? map[b] : b;
}

/* bytes of one lane (lane 0: the even addresses, the words' high bytes) from
 * lane offset o on, into the part's words, by banks of 64 KB */
static void put_lane(const load_ctx_t *c, uint8_t *part, int kind, int lane, uint32_t o, const uint8_t *data,
                     uint32_t len)
{
    while (len)
    {
        const uint32_t in_bank = o & 0x7fff;
        uint32_t n = 0x8000 - in_bank;
        if (n > len)
            n = len;
        uint8_t *d = part + bank_of(c, kind, o >> 15) * 0x10000 + 2 * in_bank + (lane ^ 1);
        for (uint32_t k = 0; k < n; k++)
            d[2 * k] = data[k];
        o += n;
        data += n;
        len -= n;
    }
}

/* bytes of one bit plane: a row of 8 pixels each, 8 rows a tile, by banks of
 * 1024 tiles */
static void put_plane(const load_ctx_t *c, uint32_t *part, int plane, uint32_t o, const uint8_t *data, uint32_t len)
{
    /* 4 bits, the leftmost pixel in the top one, to 4 pixels of 4 bits, the
     * leftmost in the low nibble */
    static const uint16_t spread[16] = {0x0000, 0x1000, 0x0100, 0x1100, 0x0010, 0x1010, 0x0110, 0x1110,
                                        0x0001, 0x1001, 0x0101, 0x1101, 0x0011, 0x1011, 0x0111, 0x1111};
    const uint32_t keep = ~(0x11111111u << plane);
    while (len)
    {
        const uint32_t in_bank = o & 0x1fff;
        uint32_t n = 0x2000 - in_bank;
        if (n > len)
            n = len;
        uint32_t *d = part + bank_of(c, S18_BANKS_TILES, o >> 13) * 0x2000 + in_bank;
        for (uint32_t k = 0; k < n; k++)
        {
            const uint32_t px = spread[data[k] >> 4] | ((uint32_t)spread[data[k] & 15] << 16);
            d[k] = (d[k] & keep) | (px << plane);
        }
        o += n;
        data += n;
        len -= n;
    }
}

static void put(void *arg, int i, uint32_t ofs, const uint8_t *data, uint32_t len)
{
    const load_ctx_t *c = (const load_ctx_t *)arg;
    const s18_romfile_t *f = &c->s->files[i];
    uint32_t o = f->offset + ofs;
    switch (f->region)
    {
    case S18_R_MAIN_EVEN:
    case S18_R_MAIN_ODD:
        put_lane(c, c->out[S18_P_MAIN], S18_BANKS_MAIN, f->region == S18_R_MAIN_ODD, o, data, len);
        break;
    case S18_R_SPRITES_EVEN:
    case S18_R_SPRITES_ODD:
        put_lane(c, c->out[S18_P_SPRITES], S18_BANKS_SPRITES, f->region == S18_R_SPRITES_ODD, o, data, len);
        break;
    case S18_R_TILES:
    {
        /* a file holds one plane */
        const uint32_t plane_size = c->size[S18_R_TILES] / 3;
        put_plane(c, (uint32_t *)c->out[S18_P_TILES], (int)(o / plane_size), o % plane_size, data, len);
        break;
    }
    case S18_R_SOUND:
        while (len)
        {
            uint32_t n = 0x2000 - (o & 0x1fff);
            if (n > len)
                n = len;
            memcpy(c->out[S18_P_SOUND] + (uint32_t)c->sound_map[o >> 13] * 0x2000 + (o & 0x1fff), data, n);
            o += n;
            data += n;
            len -= n;
        }
        break;
    case S18_R_MCU:
        memcpy(c->out[S18_P_MCU] + o, data, len);
        break;
    }
}

int s18_sound_bank_map(s18_set_id_t set, int v, uint16_t *map)
{
    const s18_set_info_t *s = &s18_sets[set];
    const uint32_t size = s18_region_size(set, v, S18_R_SOUND);
    uint8_t used[S18_SOUND_BANKS] = {0};
    const s18_files_t want = s18_variant_files(set, v);
    for (int i = 0; i < s->nfiles; i++)
    {
        const s18_romfile_t *f = &s->files[i];
        if (f->region != S18_R_SOUND || !(want & ((s18_files_t)1 << i)))
            continue;
        for (uint32_t o = f->offset; o < f->offset + f->size && o < size; o += 0x2000)
            used[o >> 13] = 1;
    }
    int n = 0;
    for (int b = 0; b < S18_SOUND_BANKS; b++)
        n += used[b];
    for (int b = 0, k = 0; map && b < S18_SOUND_BANKS; b++)
        map[b] = (uint16_t)(used[b] ? k++ : n);
    return n + 1;
}

void s18_part_sizes(s18_set_id_t set, int v, uint32_t *sizes)
{
    int main_banks, tile_banks, sprite_banks;
    s18_banks(set, v, S18_BANKS_MAIN, &main_banks);
    s18_banks(set, v, S18_BANKS_TILES, &tile_banks);
    s18_banks(set, v, S18_BANKS_SPRITES, &sprite_banks);
    for (int p = 0; p < S18_P_COUNT; p++)
        sizes[p] = 0;
    sizes[S18_P_MAIN] = (uint32_t)main_banks * 0x10000;
    sizes[S18_P_TILES] = (uint32_t)tile_banks * 0x8000;
    sizes[S18_P_SPRITES] = (uint32_t)sprite_banks * 0x10000;
    sizes[S18_P_SOUND] = (uint32_t)s18_sound_bank_map(set, v, NULL) * 0x2000;
    if (s18_sets[set].variant_mcu[v] == 1)
        sizes[S18_P_MCU] = s18_region_size(set, v, S18_R_MCU);
}

/* Whether every file lies inside its region (else the tables are wrong, and
 * nothing is loaded). */
static int files_fit(const load_ctx_t *c, s18_files_t want)
{
    for (int i = 0; i < c->s->nfiles; i++)
    {
        const s18_romfile_t *f = &c->s->files[i];
        if ((want & ((s18_files_t)1 << i)) && f->offset + f->size > c->size[f->region])
            return 0;
    }
    return 1;
}

s18_files_t s18_parts_files(s18_set_id_t set, int v, unsigned mask)
{
    static const uint8_t part_of[S18_R_COUNT] = {
        [S18_R_MAIN_EVEN] = S18_P_MAIN,       [S18_R_MAIN_ODD] = S18_P_MAIN,       [S18_R_TILES] = S18_P_TILES,
        [S18_R_SPRITES_EVEN] = S18_P_SPRITES, [S18_R_SPRITES_ODD] = S18_P_SPRITES, [S18_R_SOUND] = S18_P_SOUND,
        [S18_R_MCU] = S18_P_MCU,
    };
    const s18_set_info_t *s = &s18_sets[set];
    s18_files_t files = s18_variant_files(set, v);
    for (int i = 0; i < s->nfiles; i++)
        if (!(mask & (1u << part_of[s->files[i].region])))
            files &= ~((s18_files_t)1 << i);
    return files;
}

s18_files_t s18_load(s18_set_id_t set, int v, const s18_io_t *io, const char *dir, void *(*alloc)(uint32_t),
                     void (*free_fn)(void *), unsigned mask, const uint8_t **parts, uint32_t *part_sizes)
{
    uint32_t out_size[S18_P_COUNT];
    s18_part_sizes(set, v, out_size);
    for (int p = 0; p < S18_P_COUNT; p++)
    {
        if (!(mask & (1u << p)))
            out_size[p] = 0;
        parts[p] = NULL;
        part_sizes[p] = 0;
    }

    /* not on the stack, which is small on the board */
    load_ctx_t *c = (load_ctx_t *)alloc(sizeof(load_ctx_t));
    if (!c)
        return 0;
    memset(c, 0, sizeof(*c));
    c->s = &s18_sets[set];
    for (int r = 0; r < S18_R_COUNT; r++)
        c->size[r] = s18_region_size(set, v, r);
    s18_sound_bank_map(set, v, c->sound_map);

    const s18_files_t want = s18_parts_files(set, v, mask);
    s18_files_t got = 0;
    int ok = files_fit(c, want);
    for (int p = 0; ok && p < S18_P_COUNT; p++)
    {
        if (!out_size[p])
            continue;
        c->out[p] = (uint8_t *)alloc(out_size[p]);
        if (!c->out[p])
            ok = 0;
        else /* the sound region is MAME's ROMREGION_ERASEFF */
            memset(c->out[p], p == S18_P_SOUND ? 0xff : 0, out_size[p]);
    }
    if (ok)
        got = s18_load_files(set, want, io, dir, put, c);
    for (int p = 0; p < S18_P_COUNT; p++)
    {
        if (ok && got == want)
        {
            parts[p] = c->out[p];
            part_sizes[p] = out_size[p];
        }
        else if (c->out[p])
            free_fn(c->out[p]);
    }
    free_fn(c);
    return got;
}
