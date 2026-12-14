/*
 * The ROM sets, from MAME's sega/segas18.cpp. The files are found by size
 * and CRC32 (romload.c), so their names are only for messages.
 *
 * Michael Jackson's Moonwalker: MAME's decrypted bootleg sets of the FD1094
 * versions, which run on a plain 68000: mwalkd (World, of 317-0159),
 * mwalkud (US, of 317-0158) and mwalkjd (Japan, of 317-0157). ROM board
 * 171-5874, 8751 315-5437. The FD1094 sets themselves are not offered.
 *
 * A file that versions share is listed once, for all of them: the loader
 * matches by CRC and would otherwise find the same file twice. MAME's merged
 * zip holds every version (the clones in subfolders); a split or non-merged
 * set holds one.
 *
 * The DIP switches start at MAME's defaults, but Play Mode is fixed at 2
 * players and Coin Chute at Common (a third player and a third coin slot are
 * not offered); those two switches mean the opposite on the US version.
 */
#include "s18.h"

#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

#define V0 0x001
#define V1 0x002
#define V2 0x004

/* Generated from MAME's ROM_START blocks: ROM_LOAD16_BYTE files go to the
 * even or odd region at half their offset. */
static const s18_romfile_t files_mwalk[] = {
    {"mpr-13216.b1", 0x862d2c03, 0x40000, S18_R_TILES, 0x00000, 0x00000, 0},
    {"mpr-13217.b2", 0x7d1ac3ec, 0x40000, S18_R_TILES, 0x40000, 0x00000, 0},
    {"mpr-13218.b3", 0x56d3393c, 0x40000, S18_R_TILES, 0x80000, 0x00000, 0},
    {"mpr-13224.b11", 0xc59f107b, 0x40000, S18_R_SPRITES_ODD, 0x00000, 0x00000, 0},
    {"mpr-13231.a11", 0xa5e96346, 0x40000, S18_R_SPRITES_EVEN, 0x00000, 0x00000, 0},
    {"mpr-13223.b10", 0x364f60ff, 0x40000, S18_R_SPRITES_ODD, 0x40000, 0x00000, 0},
    {"mpr-13230.a10", 0x9550091f, 0x40000, S18_R_SPRITES_EVEN, 0x40000, 0x00000, 0},
    {"mpr-13222.b9", 0x523df3ed, 0x40000, S18_R_SPRITES_ODD, 0x80000, 0x00000, 0},
    {"mpr-13229.a9", 0xf40dc45d, 0x40000, S18_R_SPRITES_EVEN, 0x80000, 0x00000, 0},
    {"epr-13221.b8", 0x9ae7546a, 0x40000, S18_R_SPRITES_ODD, 0xc0000, 0x00000, 0},
    {"epr-13228.a8", 0xde3786be, 0x40000, S18_R_SPRITES_EVEN, 0xc0000, 0x00000, 0},
    {"epr-13225.a4", 0x56c2e82b, 0x20000, S18_R_SOUND, 0x000000, 0x00000, 0},
    {"mpr-13219.b4", 0x19e2061f, 0x40000, S18_R_SOUND, 0x080000, 0x00000, 0},
    {"mpr-13220.b5", 0x58d4d9ce, 0x40000, S18_R_SOUND, 0x100000, 0x00000, 0},
    {"mpr-13249.b6", 0x623edc5d, 0x40000, S18_R_SOUND, 0x180000, 0x00000, 0},
    {"315-5437.ic4", 0x4bf63bc1, 0x1000, S18_R_MCU, 0x00000, 0x00000, 0},
    {"bootleg_epr-13235.a6", 0x9973f6c3, 0x40000, S18_R_MAIN_EVEN, 0x00000, 0x00000, V0},
    {"bootleg_epr-13234.a5", 0xef5098e9, 0x40000, S18_R_MAIN_ODD, 0x00000, 0x00000, V0},
    {"bootleg_epr-13233.a6", 0xb34fe725, 0x40000, S18_R_MAIN_EVEN, 0x00000, 0x00000, V1},
    {"bootleg_epr-13232.a5", 0x0d100fd4, 0x40000, S18_R_MAIN_ODD, 0x00000, 0x00000, V1},
    {"bootleg_epr-13227.a6", 0xd8e00521, 0x40000, S18_R_MAIN_EVEN, 0x00000, 0x00000, V2},
    {"bootleg_epr-13226.a5", 0xcb0ba822, 0x40000, S18_R_MAIN_ODD, 0x00000, 0x00000, V2},
}; /* 22 files */

#define DIP_HELP(text) text ". Saving restarts game"
#define DIP(label, text, port, mask, names, values) {label, DIP_HELP(text), port, mask, N(values), names, values}

/* SEGA_COINAGE_LOC: coin A in the low nibble, coin B in the high one */
static const char *const coin_names[] = {
    "1 coin, 1 credit",    "1 coin, 2 credits",   "1 coin, 3 credits",   "1 coin, 4 credits",
    "1 coin, 5 credits",   "1 coin, 6 credits",   "2 coins, 3 credits",  "2 coins, 1 credit",
    "3 coins, 1 credit",   "4 coins, 1 credit",   "2 coins 1 cr., 4/3",  "2 coins 1 cr., 5/3 6/4",
    "1 coin 1 credit, 2/3", "1 coin 1 credit, 4/5", "1 coin 1 credit, 5/6", "Free play (if both)"};
static const uint8_t coin_a_values[] = {0x0f, 0x0e, 0x0d, 0x0c, 0x0b, 0x0a, 0x06, 0x09,
                                        0x08, 0x07, 0x04, 0x05, 0x01, 0x02, 0x03, 0x00};
static const uint8_t coin_b_values[] = {0xf0, 0xe0, 0xd0, 0xc0, 0xb0, 0xa0, 0x60, 0x90,
                                        0x80, 0x70, 0x40, 0x50, 0x10, 0x20, 0x30, 0x00};

static const char *const off_on_names[] = {"OFF", "ON"};
static const uint8_t demo_values[] = {0x02, 0x00};

#define COINAGE_DIPS                                                                       \
    DIP("Coin A", "Coin slot 1", S18_DIP_DSW1, 0x0f, coin_names, coin_a_values),           \
        DIP("Coin B", "Coin slot 2", S18_DIP_DSW1, 0xf0, coin_names, coin_b_values),        \
        DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values)

static const char *const credits_start_names[] = {"1 credit", "2 credits"};
static const uint8_t mwalk_credits_values[] = {0x01, 0x00};
static const char *const mwalk_lives_names[] = {"2", "3"};
static const uint8_t mwalk_lives_values[] = {0x04, 0x00};
static const char *const mwalk_vitality_names[] = {"Low", "High"};
static const uint8_t mwalk_vitality_values[] = {0x08, 0x00};
static const char *const difficulty4_names[] = {"Easy", "Normal", "Hard", "Hardest"};
static const uint8_t mwalk_difficulty_values[] = {0x80, 0xc0, 0x40, 0x00};

static const s18_dip_t dips_mwalk[] = {
    COINAGE_DIPS,
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Lives", "Lives at start", S18_DIP_DSW2, 0x04, mwalk_lives_names, mwalk_lives_values),
    DIP("Player vitality", "Energy at start", S18_DIP_DSW2, 0x08, mwalk_vitality_names, mwalk_vitality_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0xc0, difficulty4_names, mwalk_difficulty_values),
};

const s18_set_info_t s18_sets[S18_SET_COUNT] = {
    [S18_SET_MWALK] =
        {
            .title = "Moonwalker",
            .folder = "MWALK",
            .mameset = "mwalk",
            .variant_set = {"mwalkd", "mwalkud", "mwalkjd"},
            .variant_name = {"World", "US", "Japan"},
            .variant_board = {S18_ROMBOARD_5874, S18_ROMBOARD_5874, S18_ROMBOARD_5874},
            .variant_mcu = {1, 1, 1},
            .nvariants = 3,
            .files = files_mwalk,
            .nfiles = N(files_mwalk),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x40000,
                    [S18_R_MAIN_ODD] = 0x40000,
                    [S18_R_TILES] = 0xc0000,
                    [S18_R_SPRITES_EVEN] = 0x100000,
                    [S18_R_SPRITES_ODD] = 0x100000,
                    [S18_R_SOUND] = 0x200000,
                    [S18_R_MCU] = 0x1000,
                },
            .workram_size = 0x4000,
            .dips = dips_mwalk,
            .ndips = N(dips_mwalk),
            /* 1 coin 1 credit; 1 credit to start, demo sounds on, 2 lives,
             * low vitality, 2 players, common coin chute, normal */
            .dsw = {0xff, 0xfd},
            /* Play Mode (0x10) and Coin Chute (0x20): 2 players, common;
             * the US version reads both bits the other way round */
            .dsw2_fixed_mask = 0x30,
            .variant_dsw2_fixed = {0x30, 0x00, 0x30},
        },
};

uint32_t s18_region_size(s18_set_id_t set, int variant, int region)
{
    const s18_set_info_t *s = &s18_sets[set];
    if (s->variant_region_size && variant >= 0 && variant < s->nvariants)
        return s->variant_region_size[variant][region];
    return s->region_size[region];
}

const s18_dip_t *s18_variant_dips(s18_set_id_t set, int variant, int *count)
{
    (void)variant;
    *count = s18_sets[set].ndips;
    return s18_sets[set].dips;
}

void s18_dip_defaults(s18_set_id_t set, int variant, uint8_t *ports)
{
    (void)variant;
    for (int p = 0; p < S18_DIP_PORTS; p++)
        ports[p] = s18_sets[set].dsw[p];
}

int s18_dip_choice(const s18_dip_t *d, const uint8_t *ports)
{
    for (int c = 0; c < d->count; c++)
        if ((ports[d->port] & d->mask) == d->values[c])
            return c;
    return -1;
}

void s18_dip_select(const s18_dip_t *d, uint8_t *ports, int choice)
{
    ports[d->port] = (uint8_t)((ports[d->port] & ~d->mask) | d->values[choice]);
}

s18_files_t s18_variant_files(s18_set_id_t set, int v)
{
    const s18_set_info_t *s = &s18_sets[set];
    s18_files_t m = 0;
    for (int i = 0; i < s->nfiles; i++)
        if (!s->files[i].variants || (s->files[i].variants & (1u << v)))
            m |= (s18_files_t)1 << i;
    return m;
}

int s18_variant_found(s18_set_id_t set, s18_files_t found)
{
    for (int v = 0; v < s18_sets[set].nvariants; v++)
    {
        const s18_files_t need = s18_variant_files(set, v);
        if ((found & need) == need)
            return v;
    }
    return -1;
}

int s18_variant_nearest(s18_set_id_t set, s18_files_t found)
{
    int best = 0, best_missing = 1000;
    for (int v = 0; v < s18_sets[set].nvariants; v++)
    {
        const s18_files_t missing = s18_variant_files(set, v) & ~found;
        const int n = __builtin_popcountll(missing);
        if (n < best_missing)
        {
            best_missing = n;
            best = v;
        }
    }
    return best;
}
