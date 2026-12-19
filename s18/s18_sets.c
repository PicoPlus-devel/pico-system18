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
 *
 * Shadow Dancer: shdancer (World), shdancer1 (US) and shdancerj (Japan), on
 * a plain 68000, no MCU. MAME's ROM_BOARD_171_SHADOW: one 512 KB program
 * ROM, with the VDP's ports where the second one would be. The bootlegs
 * (shdancbl, shdancbla) are other hardware and not supported.
 */
#include "s18.h"

#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

#define V0 0x001
#define V1 0x002
#define V2 0x004
#define V3 0x008
#define V4 0x010
#define V5 0x020

/* Generated from MAME's ROM_START blocks: ROM_LOAD16_BYTE files go to the
 * even or odd region at half their offset. */
static const s18_romfile_t files_mwalk[] = {
    {"mpr-13216.b1", 0x862d2c03, 0x40000, S18_R_TILES, 0x00000, 0},
    {"mpr-13217.b2", 0x7d1ac3ec, 0x40000, S18_R_TILES, 0x40000, 0},
    {"mpr-13218.b3", 0x56d3393c, 0x40000, S18_R_TILES, 0x80000, 0},
    {"mpr-13224.b11", 0xc59f107b, 0x40000, S18_R_SPRITES_ODD, 0x00000, 0},
    {"mpr-13231.a11", 0xa5e96346, 0x40000, S18_R_SPRITES_EVEN, 0x00000, 0},
    {"mpr-13223.b10", 0x364f60ff, 0x40000, S18_R_SPRITES_ODD, 0x40000, 0},
    {"mpr-13230.a10", 0x9550091f, 0x40000, S18_R_SPRITES_EVEN, 0x40000, 0},
    {"mpr-13222.b9", 0x523df3ed, 0x40000, S18_R_SPRITES_ODD, 0x80000, 0},
    {"mpr-13229.a9", 0xf40dc45d, 0x40000, S18_R_SPRITES_EVEN, 0x80000, 0},
    {"epr-13221.b8", 0x9ae7546a, 0x40000, S18_R_SPRITES_ODD, 0xc0000, 0},
    {"epr-13228.a8", 0xde3786be, 0x40000, S18_R_SPRITES_EVEN, 0xc0000, 0},
    {"epr-13225.a4", 0x56c2e82b, 0x20000, S18_R_SOUND, 0x000000, 0},
    {"mpr-13219.b4", 0x19e2061f, 0x40000, S18_R_SOUND, 0x080000, 0},
    {"mpr-13220.b5", 0x58d4d9ce, 0x40000, S18_R_SOUND, 0x100000, 0},
    {"mpr-13249.b6", 0x623edc5d, 0x40000, S18_R_SOUND, 0x180000, 0},
    {"315-5437.ic4", 0x4bf63bc1, 0x1000, S18_R_MCU, 0x00000, 0},
    {"bootleg_epr-13235.a6", 0x9973f6c3, 0x40000, S18_R_MAIN_EVEN, 0x00000, V0},
    {"bootleg_epr-13234.a5", 0xef5098e9, 0x40000, S18_R_MAIN_ODD, 0x00000, V0},
    {"bootleg_epr-13233.a6", 0xb34fe725, 0x40000, S18_R_MAIN_EVEN, 0x00000, V1},
    {"bootleg_epr-13232.a5", 0x0d100fd4, 0x40000, S18_R_MAIN_ODD, 0x00000, V1},
    {"bootleg_epr-13227.a6", 0xd8e00521, 0x40000, S18_R_MAIN_EVEN, 0x00000, V2},
    {"bootleg_epr-13226.a5", 0xcb0ba822, 0x40000, S18_R_MAIN_ODD, 0x00000, V2},
}; /* 22 files */

static const s18_romfile_t files_shdancer[] = {
    {"mpr-12712.b1", 0x9bdabe3d, 0x40000, S18_R_TILES, 0x00000, 0},
    {"mpr-12713.b2", 0x852d2b1c, 0x40000, S18_R_TILES, 0x40000, 0},
    {"mpr-12714.b3", 0x448226ce, 0x40000, S18_R_TILES, 0x80000, 0},
    {"mpr-12719.b11", 0xd6888534, 0x40000, S18_R_SPRITES_ODD, 0x00000, 0},
    {"mpr-12726.a11", 0xff344945, 0x40000, S18_R_SPRITES_EVEN, 0x00000, 0},
    {"mpr-12718.b10", 0xba2efc0c, 0x40000, S18_R_SPRITES_ODD, 0x40000, 0},
    {"mpr-12725.a10", 0x268a0c17, 0x40000, S18_R_SPRITES_EVEN, 0x40000, 0},
    {"mpr-12717.b9", 0xc81cc4f8, 0x40000, S18_R_SPRITES_ODD, 0x80000, 0},
    {"mpr-12724.a9", 0x0f4903dc, 0x40000, S18_R_SPRITES_EVEN, 0x80000, 0},
    {"epr-12716.b8", 0xa870e629, 0x40000, S18_R_SPRITES_ODD, 0xc0000, 0},
    {"epr-12723.a8", 0xc606cf90, 0x40000, S18_R_SPRITES_EVEN, 0xc0000, 0},
    {"mpr-12715.b4", 0x07051a52, 0x40000, S18_R_SOUND, 0x080000, 0},
    {"epr-12987.a4", 0xd1c020cc, 0x20000, S18_R_SOUND, 0x000000, V0},
    {"epr-12720.a4", 0x7a0d8de1, 0x20000, S18_R_SOUND, 0x000000, V1 | V2},
    {"epr-12774b.a6", 0x3d5b3fa9, 0x40000, S18_R_MAIN_EVEN, 0x00000, V0},
    {"epr-12773b.a5", 0x2596004e, 0x40000, S18_R_MAIN_ODD, 0x00000, V0},
    {"epr-12772b.a6", 0x6868a4d4, 0x40000, S18_R_MAIN_EVEN, 0x00000, V1},
    {"epr-12771b.a5", 0x04e30c84, 0x40000, S18_R_MAIN_ODD, 0x00000, V1},
    {"epr-12722b.a6", 0xc00552a2, 0x40000, S18_R_MAIN_EVEN, 0x00000, V2},
    {"epr-12721b.a5", 0x653d351a, 0x40000, S18_R_MAIN_ODD, 0x00000, V2},
}; /* 20 files */

static const s18_romfile_t files_astorm[] = {
    {"epr-13073.bin", 0xdf5d0a61, 0x40000, S18_R_TILES, 0x000000, 0},
    {"epr-13074.bin", 0x787afab8, 0x40000, S18_R_TILES, 0x040000, 0},
    {"epr-13075.bin", 0x4e01b477, 0x40000, S18_R_TILES, 0x080000, 0},
    {"mpr-13082.bin", 0xa782b704, 0x40000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"mpr-13089.bin", 0x2a4227f0, 0x40000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"mpr-13081.bin", 0xeb510228, 0x40000, S18_R_SPRITES_ODD, 0x040000, 0},
    {"mpr-13088.bin", 0x3b6b4c55, 0x40000, S18_R_SPRITES_EVEN, 0x040000, 0},
    {"mpr-13080.bin", 0xe668eefb, 0x40000, S18_R_SPRITES_ODD, 0x080000, 0},
    {"mpr-13087.bin", 0x2293427d, 0x40000, S18_R_SPRITES_EVEN, 0x080000, 0},
    {"epr-13079.bin", 0xde9221ed, 0x40000, S18_R_SPRITES_ODD, 0x0c0000, 0},
    {"epr-13086.bin", 0x8c9a71c4, 0x40000, S18_R_SPRITES_EVEN, 0x0c0000, 0},
    {"epr-13076.bin", 0x94e6c76e, 0x40000, S18_R_SOUND, 0x080000, 0},
    {"epr-13077.bin", 0xe2ec0d8d, 0x40000, S18_R_SOUND, 0x100000, 0},
    {"epr-13078.bin", 0x15684dc5, 0x40000, S18_R_SOUND, 0x180000, 0},
    {"bootleg_epr-13165.a6", 0x2a0dbff5, 0x40000, S18_R_MAIN_EVEN, 0x000000, V0},
    {"bootleg_epr-13164.a5", 0xf981a183, 0x40000, S18_R_MAIN_ODD, 0x000000, V0},
    {"epr-13083.bin", 0x5df3af20, 0x20000, S18_R_SOUND, 0x000000, V0 | V1},
    {"bootleg_epr-13095.a6", 0xa29b1eea, 0x40000, S18_R_MAIN_EVEN, 0x000000, V1},
    {"bootleg_epr-13094.a5", 0x81f4c6b6, 0x40000, S18_R_MAIN_ODD, 0x000000, V1},
    {"bootleg_epr-13085.a6", 0xc0d7f3c2, 0x40000, S18_R_MAIN_EVEN, 0x000000, V2},
    {"bootleg_epr-13084.a5", 0x006635f0, 0x40000, S18_R_MAIN_ODD, 0x000000, V2},
    {"epr-13083b.bin", 0x169b4b5f, 0x20000, S18_R_SOUND, 0x000000, V2},
}; /* 22 files */

static const s18_romfile_t files_bloxeed[] = {
    {"bootleg_epr-12911.a6", 0x2d634453, 0x20000, S18_R_MAIN_EVEN, 0x000000, 0},
    {"bootleg_epr-12910.a5", 0xe6d2e9cc, 0x20000, S18_R_MAIN_ODD, 0x000000, 0},
    {"opr-12884.b1", 0xe024aa33, 0x10000, S18_R_TILES, 0x000000, 0},
    {"opr-12885.b2", 0x8041b814, 0x10000, S18_R_TILES, 0x010000, 0},
    {"opr-12886.b3", 0xde32285e, 0x10000, S18_R_TILES, 0x020000, 0},
    {"opr-12891.a11", 0x90d31a8c, 0x10000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"opr-12887.b11", 0xf0c0f49d, 0x10000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"epr-12888.a4", 0x6f2fc63c, 0x20000, S18_R_SOUND, 0x000000, 0},
}; /* 8 files */

static const s18_romfile_t files_cltchitr[] = {
    {"mpr-13773.c1", 0x3fc600e5, 0x80000, S18_R_TILES, 0x000000, 0},
    {"mpr-13774.c2", 0x2411a824, 0x80000, S18_R_TILES, 0x080000, 0},
    {"mpr-13775.c3", 0xcf527bf6, 0x80000, S18_R_TILES, 0x100000, 0},
    {"mpr-13779.c10", 0xc707f416, 0x80000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"mpr-13787.a10", 0xf05c68c6, 0x80000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"mpr-13780.c11", 0xa4c341e0, 0x80000, S18_R_SPRITES_ODD, 0x100000, 0},
    {"mpr-13788.a11", 0x0106fea6, 0x80000, S18_R_SPRITES_EVEN, 0x100000, 0},
    {"mpr-13781.c12", 0xf33b13af, 0x80000, S18_R_SPRITES_ODD, 0x200000, 0},
    {"mpr-13789.a12", 0x09ba8835, 0x80000, S18_R_SPRITES_EVEN, 0x200000, 0},
    {"bootleg_epr-13794.a4", 0xb15de2c5, 0x40000, S18_R_MAIN_EVEN, 0x000000, V0},
    {"bootleg_epr-13795.a6", 0x8fc7e524, 0x40000, S18_R_MAIN_ODD, 0x000000, V0},
    {"epr-13784.a5", 0x80c8180d, 0x40000, S18_R_MAIN_EVEN, 0x040000, V0},
    {"epr-13786.a7", 0x3095dac0, 0x40000, S18_R_MAIN_ODD, 0x040000, V0},
    {"epr-13793.c7", 0xa3d31944, 0x80000, S18_R_SOUND, 0x000000, V0},
    {"epr-13792.c6", 0x808f9695, 0x80000, S18_R_SOUND, 0x080000, V0},
    {"epr-13791.c5", 0x35c16d80, 0x80000, S18_R_SOUND, 0x100000, V0},
    {"bootleg_epr-13783.a4", 0xdafd48af, 0x40000, S18_R_MAIN_EVEN, 0x000000, V1},
    {"bootleg_epr-13796.a6", 0x219aae33, 0x40000, S18_R_MAIN_ODD, 0x000000, V1},
    {"epr-13785.a5", 0x09714762, 0x40000, S18_R_MAIN_EVEN, 0x040000, V1},
    {"epr-13797.a7", 0x361ade9f, 0x40000, S18_R_MAIN_ODD, 0x040000, V1},
    {"epr-13782.c13", 0x73790852, 0x40000, S18_R_SPRITES_ODD, 0x300000, V1},
    {"epr-13790.a13", 0x23849101, 0x40000, S18_R_SPRITES_EVEN, 0x300000, V1},
    {"epr-13778.c7", 0x35e86146, 0x20000, S18_R_SOUND, 0x000000, V1},
    {"epr-13777.c6", 0xd1524782, 0x80000, S18_R_SOUND, 0x080000, V1},
    {"epr-13776.c5", 0x282ac9fe, 0x80000, S18_R_SOUND, 0x100000, V1},
}; /* 25 files */

static const s18_romfile_t files_ddcrew[] = {
    {"mpr-14139.a5", 0x06c31531, 0x40000, S18_R_MAIN_EVEN, 0x040000, 0},
    {"mpr-14141.a7", 0x080a494b, 0x40000, S18_R_MAIN_ODD, 0x040000, 0},
    {"epr-14127.c1", 0x2228cd88, 0x40000, S18_R_TILES, 0x000000, 0},
    {"epr-14128.c2", 0xedba8e10, 0x40000, S18_R_TILES, 0x040000, 0},
    {"epr-14129.c3", 0xe8ecc305, 0x40000, S18_R_TILES, 0x080000, 0},
    {"mpr-14134.c10", 0x4fda6a4b, 0x80000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"mpr-14142.a10", 0x3cbf1f2a, 0x80000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"mpr-14135.c11", 0xe9c74876, 0x80000, S18_R_SPRITES_ODD, 0x100000, 0},
    {"mpr-14143.a11", 0x59022c31, 0x80000, S18_R_SPRITES_EVEN, 0x100000, 0},
    {"mpr-14136.c12", 0x720d9858, 0x80000, S18_R_SPRITES_ODD, 0x200000, 0},
    {"mpr-14144.a12", 0x7775fdd4, 0x80000, S18_R_SPRITES_EVEN, 0x200000, 0},
    {"epr-14137.c13", 0x846c4265, 0x80000, S18_R_SPRITES_ODD, 0x300000, 0},
    {"epr-14145.a13", 0x0e76c797, 0x80000, S18_R_SPRITES_EVEN, 0x300000, 0},
    {"epr-14133.c7", 0xcff96665, 0x20000, S18_R_SOUND, 0x000000, 0},
    {"mpr-14132.c6", 0x1fae0220, 0x80000, S18_R_SOUND, 0x080000, 0},
    {"mpr-14131.c5", 0xbe5a7d0b, 0x80000, S18_R_SOUND, 0x100000, 0},
    {"epr-14130.c4", 0x948f34a1, 0x80000, S18_R_SOUND, 0x180000, 0},
    {"bootleg_epr-14148.a4", 0xf3ddb3b9, 0x40000, S18_R_MAIN_EVEN, 0x000000, V0},
    {"bootleg_epr-14149.a6", 0x98a83ee1, 0x40000, S18_R_MAIN_ODD, 0x000000, V0},
    {"bootleg_epr-14138.a4", 0x1a586bb2, 0x40000, S18_R_MAIN_EVEN, 0x000000, V1},
    {"bootleg_epr-14140.a6", 0x43e030ae, 0x40000, S18_R_MAIN_ODD, 0x000000, V1},
    {"bootleg_epr-14160.a4", 0x22a6c8e3, 0x40000, S18_R_MAIN_EVEN, 0x000000, V2},
    {"bootleg_epr-14161.a6", 0xd9eaba00, 0x40000, S18_R_MAIN_ODD, 0x000000, V2},
    {"bootleg_epr-14154.a4", 0x95749c77, 0x40000, S18_R_MAIN_EVEN, 0x000000, V3},
    {"bootleg_epr-14155.a6", 0xbef3c932, 0x40000, S18_R_MAIN_ODD, 0x000000, V3},
    {"bootleg_epr-14152.a4", 0x41b782d0, 0x40000, S18_R_MAIN_EVEN, 0x000000, V4},
    {"bootleg_epr-14153.a6", 0x48070486, 0x40000, S18_R_MAIN_ODD, 0x000000, V4},
    {"bootleg_epr-14150.a4", 0x1f267de5, 0x40000, S18_R_MAIN_EVEN, 0x000000, V5},
    {"bootleg_epr-14151.a6", 0x35074062, 0x40000, S18_R_MAIN_ODD, 0x000000, V5},
}; /* 29 files */

static const s18_romfile_t files_hamaway[] = {
    {"4.bin", 0xcc0981e1, 0x40000, S18_R_MAIN_EVEN, 0x000000, 0},
    {"6.bin", 0xe8599ee6, 0x40000, S18_R_MAIN_ODD, 0x000000, 0},
    {"5.bin", 0xfdb247fd, 0x40000, S18_R_MAIN_EVEN, 0x040000, 0},
    {"7.bin", 0x63711470, 0x40000, S18_R_MAIN_ODD, 0x040000, 0},
    {"c10.bin", 0xc55cb5cf, 0x40000, S18_R_TILES, 0x000000, 0},
    {"1.bin", 0x33be003f, 0x40000, S18_R_TILES, 0x040000, 0},
    {"c11.bin", 0x37787915, 0x40000, S18_R_TILES, 0x080000, 0},
    {"2.bin", 0x60ca5c9f, 0x40000, S18_R_TILES, 0x0c0000, 0},
    {"c12.bin", 0xf12f1cf3, 0x40000, S18_R_TILES, 0x100000, 0},
    {"3.bin", 0x520aa7ae, 0x40000, S18_R_TILES, 0x140000, 0},
    {"c17.bin", 0xaa28d7aa, 0x40000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"10.bin", 0xc4c95161, 0x40000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"c18.bin", 0x0f8fe8bb, 0x40000, S18_R_SPRITES_ODD, 0x040000, 0},
    {"11.bin", 0x2b5eacbc, 0x40000, S18_R_SPRITES_EVEN, 0x040000, 0},
    {"c19.bin", 0x3c616caa, 0x40000, S18_R_SPRITES_ODD, 0x080000, 0},
    {"12.bin", 0xc7bbd579, 0x40000, S18_R_SPRITES_EVEN, 0x080000, 0},
    {"c16.bin", 0x913cc18c, 0x40000, S18_R_SOUND, 0x000000, 0},
    {"c15.bin", 0xb53694fc, 0x40000, S18_R_SOUND, 0x080000, 0},
}; /* 18 files */

static const s18_romfile_t files_lghost[] = {
    {"epr-13411.a5", 0x5160167b, 0x40000, S18_R_MAIN_EVEN, 0x040000, 0},
    {"epr-13413.a7", 0x656b3bd8, 0x40000, S18_R_MAIN_ODD, 0x040000, 0},
    {"epr-13414.c1", 0xdada2419, 0x40000, S18_R_TILES, 0x000000, 0},
    {"epr-13415.c2", 0xbbb62c48, 0x40000, S18_R_TILES, 0x040000, 0},
    {"epr-13416.c3", 0x1d11dbae, 0x40000, S18_R_TILES, 0x080000, 0},
    {"epr-13603.a10", 0x5350a94e, 0x80000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"epr-13604.c10", 0x4009c8e5, 0x80000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"mpr-13421.a11", 0x2fc75890, 0x80000, S18_R_SPRITES_EVEN, 0x100000, 0},
    {"mpr-13424.c11", 0xfb98d920, 0x80000, S18_R_SPRITES_ODD, 0x100000, 0},
    {"mpr-13422.a12", 0x48a0754d, 0x80000, S18_R_SPRITES_EVEN, 0x200000, 0},
    {"mpr-13425.c12", 0xf8252589, 0x80000, S18_R_SPRITES_ODD, 0x200000, 0},
    {"mpr-13423.a13", 0x335bbc9d, 0x80000, S18_R_SPRITES_EVEN, 0x300000, 0},
    {"mpr-13426.c13", 0x5cfb1e25, 0x80000, S18_R_SPRITES_ODD, 0x300000, 0},
    {"epr-13417.c7", 0xcd7beb49, 0x20000, S18_R_SOUND, 0x000000, 0},
    {"mpr-13420.c6", 0x3de0dee4, 0x40000, S18_R_SOUND, 0x080000, 0},
    {"mpr-13419.c5", 0xe7021b0a, 0x40000, S18_R_SOUND, 0x100000, 0},
    {"mpr-13418.c4", 0x0732594d, 0x40000, S18_R_SOUND, 0x180000, 0},
    {"bootleg_epr-13429.a4", 0x3d641671, 0x40000, S18_R_MAIN_EVEN, 0x000000, V0},
    {"bootleg_epr-13430.a6", 0xf0ba14be, 0x40000, S18_R_MAIN_ODD, 0x000000, V0},
    {"bootleg_epr-13427.a4", 0x8e9e092e, 0x40000, S18_R_MAIN_EVEN, 0x000000, V1},
    {"bootleg_epr-13428.a6", 0x346d4ba3, 0x40000, S18_R_MAIN_ODD, 0x000000, V1},
}; /* 21 files */

static const s18_romfile_t files_wwallyj[] = {
    {"mpr-14719.c1", 0x8b58c743, 0x40000, S18_R_TILES, 0x000000, 0},
    {"mpr-14720.c2", 0xf96d19f4, 0x40000, S18_R_TILES, 0x040000, 0},
    {"mpr-14721.c3", 0xc4ced91d, 0x40000, S18_R_TILES, 0x080000, 0},
    {"mpr-14726.c10", 0x7213d1d3, 0x100000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"mpr-14732.a10", 0x04ced549, 0x100000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"mpr-14727.c11", 0x3b74e0f0, 0x100000, S18_R_SPRITES_ODD, 0x100000, 0},
    {"mpr-14733.a11", 0x6da0444f, 0x100000, S18_R_SPRITES_EVEN, 0x100000, 0},
    {"mpr-14728.c12", 0x5b921587, 0x80000, S18_R_SPRITES_ODD, 0x200000, 0},
    {"mpr-14734.a12", 0x6f3f5ed9, 0x80000, S18_R_SPRITES_EVEN, 0x200000, 0},
    {"epr-14725.c7", 0x2b29684f, 0x20000, S18_R_SOUND, 0x000000, 0},
    {"mpr-14724.c6", 0x47cbea86, 0x80000, S18_R_SOUND, 0x080000, 0},
    {"mpr-14723.c5", 0xbc5adc27, 0x80000, S18_R_SOUND, 0x100000, 0},
    {"mpr-14722.c4", 0x1bd081f8, 0x80000, S18_R_SOUND, 0x180000, 0},
    {"bootleg_epr-14730b.a4", 0x1d46f791, 0x40000, S18_R_MAIN_EVEN, 0x000000, V0},
    {"bootleg_epr-14731b.a6", 0xa0f6325e, 0x40000, S18_R_MAIN_ODD, 0x000000, V0},
    {"bootleg_epr-14730a.a4", 0x0d9fb6df, 0x40000, S18_R_MAIN_EVEN, 0x000000, V1},
    {"bootleg_epr-14731a.a6", 0xb88c140d, 0x40000, S18_R_MAIN_ODD, 0x000000, V1},
}; /* 17 files */

static const s18_romfile_t files_desertbr[] = {
    {"epr-14793.a5", 0xdc9d7af3, 0x80000, S18_R_MAIN_EVEN, 0x080000, 0},
    {"epr-14795.a7", 0x7e5bf7d9, 0x80000, S18_R_MAIN_ODD, 0x080000, 0},
    {"mpr-14781.c1", 0xc4f7d7aa, 0x100000, S18_R_TILES, 0x000000, 0},
    {"mpr-14782.c2", 0xccc98d05, 0x100000, S18_R_TILES, 0x100000, 0},
    {"mpr-14783.c3", 0xef202bec, 0x100000, S18_R_TILES, 0x200000, 0},
    {"mpr-14788.c10", 0xb5b05536, 0x100000, S18_R_SPRITES_ODD, 0x000000, 0},
    {"mpr-14796.a10", 0xc033220a, 0x100000, S18_R_SPRITES_EVEN, 0x000000, 0},
    {"mpr-14789.c11", 0x0f9bcb97, 0x100000, S18_R_SPRITES_ODD, 0x100000, 0},
    {"mpr-14797.a11", 0x4c301cc9, 0x100000, S18_R_SPRITES_EVEN, 0x100000, 0},
    {"mpr-14790.c12", 0x6a07ac27, 0x100000, S18_R_SPRITES_ODD, 0x200000, 0},
    {"mpr-14798.a12", 0x50634625, 0x100000, S18_R_SPRITES_EVEN, 0x200000, 0},
    {"mpr-14791.c13", 0xa4ae352b, 0x100000, S18_R_SPRITES_ODD, 0x300000, 0},
    {"mpr-14799.a13", 0xaeb7b025, 0x100000, S18_R_SPRITES_EVEN, 0x300000, 0},
    {"epr-14787.c7", 0xcc6feec7, 0x40000, S18_R_SOUND, 0x000000, 0},
    {"mpr-14786.c6", 0xcc8349f2, 0x80000, S18_R_SOUND, 0x080000, 0},
    {"mpr-14785.c5", 0x7babba13, 0x80000, S18_R_SOUND, 0x100000, 0},
    {"mpr-14784.c4", 0x073878e4, 0x80000, S18_R_SOUND, 0x180000, 0},
    {"bootleg_epr-14802.a4", 0xaf74af1c, 0x80000, S18_R_MAIN_EVEN, 0x000000, V0},
    {"bootleg_epr-14902.a6", 0xc883404b, 0x80000, S18_R_MAIN_ODD, 0x000000, V0},
    {"bootleg_epr-14792.a4", 0xfd8ed26d, 0x80000, S18_R_MAIN_EVEN, 0x000000, V1},
    {"bootleg_epr-14794.a6", 0x399f167d, 0x80000, S18_R_MAIN_ODD, 0x000000, V1},
}; /* 21 files */

/* Which banks of a region hold the same (s18_set_info_t's bank_map), the same
 * for every version of a game: from the ROMs of all its versions. */
static const uint8_t tiles_map_astorm[32] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 28, 28, 28,
};

static const uint8_t main_map_bloxeed[4] = {
    0, 1, 2, 2,
};

static const uint8_t main_map_cltchitr[16] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 7,
};
static const uint8_t tiles_map_cltchitr[64] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
};
static const uint8_t sprites_map_cltchitr[128] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    17, 18, 19, 20, 21, 22, 23, 20, 24, 25, 26, 27, 28, 20, 20, 20,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 20,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    44, 45, 46, 47, 48, 49, 50, 51, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
};

static const uint8_t main_map_ddcrew[16] = {
    0, 1, 2, 3, 4, 5, 6, 6, 7, 8, 9, 6, 10, 11, 12, 13,
};
static const uint8_t tiles_map_ddcrew[32] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 11,
};
static const uint8_t sprites_map_ddcrew[128] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    49, 50, 51, 30, 52, 53, 54, 30, 55, 56, 57, 58, 59, 60, 61, 62,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
};

static const uint8_t main_map_hamaway[16] = {
    0, 1, 2, 3, 4, 4, 4, 4, 5, 6, 7, 8, 9, 10, 11, 4,
};
static const uint8_t tiles_map_hamaway[64] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 43, 43, 43, 43,
    43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43,
};
static const uint8_t sprites_map_hamaway[32] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 15, 15, 18, 19, 15, 15, 20, 20, 20, 20, 20, 20, 20, 20,
};

static const uint8_t tiles_map_lghost[32] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 7, 23, 7, 7, 7, 7, 7, 7, 7,
};
static const uint8_t sprites_map_lghost[128] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 30, 30,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    47, 48, 49, 50, 51, 52, 53, 54, 55, 30, 30, 30, 30, 30, 30, 30,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
};

static const uint8_t sprites_map_wwallyj[80] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 7, 9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 7, 26, 7, 27, 28,
    29, 30, 31, 32, 33, 34, 35, 36, 37, 7, 38, 7, 39, 40, 41, 7,
    42, 7, 43, 44, 45, 46, 47, 7, 48, 49, 50, 51, 52, 53, 54, 55,
    56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 7,
};

static const uint8_t main_map_desertbr[32] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 11, 11, 11, 11,
    12, 13, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
};
static const uint8_t tiles_map_desertbr[128] = {
    0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 2, 2,
    17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
    33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48,
    49, 50, 51, 52, 53, 54, 55, 2, 56, 57, 2, 2, 2, 2, 2, 2,
    58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58,
    58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58,
    58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58, 58,
};
static const uint8_t sprites_map_desertbr[128] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 14, 15, 18, 19, 20, 21, 18, 19, 22, 23, 24, 25, 26, 27,
    24, 28, 29, 30, 24, 31, 29, 30, 32, 33, 34, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 44, 45, 46, 30, 47, 30, 30, 30, 48, 49, 30, 30,
    50, 51, 14, 15, 52, 53, 30, 30, 54, 55, 56, 57, 58, 59, 60, 30,
    61, 62, 63, 64, 65, 66, 67, 68, 69, 30, 30, 30, 44, 70, 71, 30,
    72, 73, 74, 30, 75, 76, 30, 30, 54, 55, 56, 57, 58, 77, 78, 30,
    79, 80, 81, 82, 83, 84, 30, 30, 85, 86, 87, 88, 89, 90, 91, 30,
};

#define DIP_HELP(text) text ". Saving restarts game"
#define DIP(label, text, port, mask, names, values) {label, DIP_HELP(text), port, mask, N(values), names, values}

/* an option of the port (S18_DIP_OPTS): it applies at once, without a restart */
#define OPT(label, text, mask, names, values) {label, text, S18_DIP_OPTS, mask, N(values), names, values}
#define OPT_FLASHING OPT("Flashing", "Flashing effects", S18_OPT_FLASHING, off_on_names, flashing_values)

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

#define COIN_DIPS                                                                          \
    DIP("Coin A", "Coin slot 1", S18_DIP_DSW1, 0x0f, coin_names, coin_a_values),           \
        DIP("Coin B", "Coin slot 2", S18_DIP_DSW1, 0xf0, coin_names, coin_b_values)
#define COINAGE_DIPS                                                                       \
    COIN_DIPS,                                                                             \
        DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values)

static const char *const credits_start_names[] = {"1 credit", "2 credits"};
static const uint8_t mwalk_credits_values[] = {0x01, 0x00};
static const char *const mwalk_lives_names[] = {"2", "3"};
static const uint8_t mwalk_lives_values[] = {0x04, 0x00};
static const char *const mwalk_vitality_names[] = {"Low", "High"};
static const uint8_t mwalk_vitality_values[] = {0x08, 0x00};
static const char *const difficulty4_names[] = {"Easy", "Normal", "Hard", "Hardest"};
static const uint8_t mwalk_difficulty_values[] = {0x80, 0xc0, 0x40, 0x00};

static const char *const shdancer_lives_names[] = {"2", "3", "4", "5"};
static const uint8_t shdancer_lives_values[] = {0x00, 0x0c, 0x08, 0x04};
static const uint8_t shdancer_difficulty_values[] = {0x20, 0x30, 0x10, 0x00};
static const char *const shdancer_time_names[] = {"2:20", "2:40", "3:00", "3:30"};
static const uint8_t shdancer_time_values[] = {0x00, 0x40, 0xc0, 0x80};
static const uint8_t boss_flash_values[] = {S18_OPT_NO_BOSS_FLASH, 0x00};
static const uint8_t flashing_values[] = {0x00, S18_OPT_FLASHING};

static const char *const difficulty8_names[] = {"Easiest", "Easier", "Easy", "Normal", "Hard", "Harder", "Hardest", "Special"};
static const uint8_t astorm_difficulty_values[] = {0x04, 0x08, 0x0c, 0x1c, 0x10, 0x14, 0x18, 0x00};
static const uint8_t lghost_difficulty_values[] = {0x0c, 0x14, 0x18, 0x1c, 0x10, 0x04, 0x08, 0x00};

static const char *const no_yes_names[] = {"No", "Yes"};
static const uint8_t bloxeed_vs_values[] = {0x00, 0x01};
static const char *const bloxeed_lines_names[] = {"2", "3", "4"};
static const uint8_t bloxeed_lines_values[] = {0x04, 0x0c, 0x08};
static const uint8_t bloxeed_speed_values[] = {0x00, 0x80};

static const char *const cltchitr_time1_names[] = {"1 cr 6, 2 cr 18 outs", "1 cr 6 outs 7 min", "1 cr 12 outs 12 min",
                                                   "2 cr 18 outs 14 min"};
static const uint8_t cltchitr_time1_values[] = {0x0c, 0x00, 0x08, 0x04};
static const char *const cltchitr_time2_names[] = {"2 cr 6, 4 cr 18 outs", "2 cr 6 outs 8 min", "2 cr 12 outs 14 min",
                                                   "4 cr 18 outs 16 min"};
static const uint8_t cltchitr_time2_values[] = {0x30, 0x00, 0x20, 0x10};
static const char *const cltchitr_difficulty_names[] = {"Easiest", "Easy", "Normal", "Hard"};
static const uint8_t cltchitr_difficulty_values[] = {0x40, 0x80, 0xc0, 0x00};

static const uint8_t ddcrew_demo_values[] = {0x08, 0x00};
static const char *const ddcrew_start_names[] = {"Start", "Attack"};
static const uint8_t ddcrew_start_values[] = {0x02, 0x00};
static const char *const ddcrew_lives_names[] = {"2, continue 2", "2, continue 3", "3, continue 3", "3, continue 4"};
static const uint8_t ddcrew_lives_values[] = {0x10, 0x20, 0x30, 0x00};

static const uint8_t hamaway_difficulty_values[] = {0x02, 0x03, 0x01, 0x00};
static const char *const hamaway_lives_names[] = {"1", "2", "3", "5"};
static const uint8_t hamaway_lives_values[] = {0x08, 0x04, 0x0c, 0x00};
static const uint8_t hamaway_demo_values[] = {0x40, 0x00};
static const uint8_t hamaway_credits_values[] = {0x80, 0x00};

static const uint8_t lghost_continue_values[] = {0x00, 0x20};
static const uint8_t wwallyj_difficulty_values[] = {0x40, 0x60, 0x20, 0x00};

static const s18_dip_t dips_mwalk[] = {
    COINAGE_DIPS,
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Lives", "Lives at start", S18_DIP_DSW2, 0x04, mwalk_lives_names, mwalk_lives_values),
    DIP("Player vitality", "Energy at start", S18_DIP_DSW2, 0x08, mwalk_vitality_names, mwalk_vitality_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0xc0, difficulty4_names, mwalk_difficulty_values),
};

static const s18_dip_t dips_shdancer[] = {
    COINAGE_DIPS,
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Lives", "Lives at start", S18_DIP_DSW2, 0x0c, shdancer_lives_names, shdancer_lives_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0x30, difficulty4_names, shdancer_difficulty_values),
    DIP("Time", "Time for a stage", S18_DIP_DSW2, 0xc0, shdancer_time_names, shdancer_time_values),
    OPT("Boss flash", "Flashing locomotive in stage 2-4", S18_OPT_NO_BOSS_FLASH, off_on_names, boss_flash_values),
};

static const s18_dip_t dips_astorm[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values),
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0x1c, difficulty8_names, astorm_difficulty_values),
    OPT_FLASHING,
};

static const s18_dip_t dips_bloxeed[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values),
    DIP("VS mode", "Player against player", S18_DIP_DSW2, 0x01, no_yes_names, bloxeed_vs_values),
    DIP("Lines per level", "Lines per level", S18_DIP_DSW2, 0x0c, bloxeed_lines_names, bloxeed_lines_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0x30, difficulty4_names, shdancer_difficulty_values),
    DIP("High speed", "High speed mode", S18_DIP_DSW2, 0x80, off_on_names, bloxeed_speed_values),
};

static const s18_dip_t dips_cltchitr[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values),
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Game, 1 player", "Length", S18_DIP_DSW2, 0x0c, cltchitr_time1_names, cltchitr_time1_values),
    DIP("Game, 2 players", "Length", S18_DIP_DSW2, 0x30, cltchitr_time2_names, cltchitr_time2_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0xc0, cltchitr_difficulty_names, cltchitr_difficulty_values),
    OPT_FLASHING,
};

static const s18_dip_t dips_ddcrew[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x08, off_on_names, ddcrew_demo_values),
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Start with", "Button to start", S18_DIP_DSW2, 0x02, ddcrew_start_names, ddcrew_start_values),
    DIP("Lives", "Lives at start", S18_DIP_DSW2, 0x30, ddcrew_lives_names, ddcrew_lives_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0xc0, difficulty4_names, mwalk_difficulty_values),
    OPT_FLASHING,
};

static const s18_dip_t dips_desertbr[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values),
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0xc0, difficulty4_names, mwalk_difficulty_values),
    OPT_FLASHING,
};

static const s18_dip_t dips_hamaway[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x40, off_on_names, hamaway_demo_values),
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x80, credits_start_names, hamaway_credits_values),
    DIP("Lives", "Lives at start", S18_DIP_DSW2, 0x0c, hamaway_lives_names, hamaway_lives_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0x03, difficulty4_names, hamaway_difficulty_values),
    OPT_FLASHING,
};

static const s18_dip_t dips_lghost[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values),
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Continue", "Continues", S18_DIP_DSW2, 0x20, no_yes_names, lghost_continue_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0x1c, difficulty8_names, lghost_difficulty_values),
    OPT_FLASHING,
};

static const s18_dip_t dips_wwallyj[] = {
    COIN_DIPS,
    DIP("Demo sounds", "Sound in attract", S18_DIP_DSW2, 0x02, off_on_names, demo_values),
    DIP("Credits to start", "Credits to start", S18_DIP_DSW2, 0x01, credits_start_names, mwalk_credits_values),
    DIP("Difficulty", "Game difficulty", S18_DIP_DSW2, 0x60, difficulty4_names, wwallyj_difficulty_values),
    OPT_FLASHING,
};

/* Clutch Hitter: the Japanese version has more sprites */
static const uint32_t sizes_cltchitr[2][S18_R_COUNT] = {
    {
        [S18_R_MAIN_EVEN] = 0x80000,
        [S18_R_MAIN_ODD] = 0x80000,
        [S18_R_TILES] = 0x180000,
        [S18_R_SPRITES_EVEN] = 0x300000,
        [S18_R_SPRITES_ODD] = 0x300000,
        [S18_R_SOUND] = 0x200000,
    },
    {
        [S18_R_MAIN_EVEN] = 0x80000,
        [S18_R_MAIN_ODD] = 0x80000,
        [S18_R_TILES] = 0x180000,
        [S18_R_SPRITES_EVEN] = 0x400000,
        [S18_R_SPRITES_ODD] = 0x400000,
        [S18_R_SOUND] = 0x200000,
    },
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
            .nbuttons = 2,
        },
    [S18_SET_SHDANCER] =
        {
            .title = "Shadow Dancer",
            .folder = "SHDANCER",
            .mameset = "shdancer",
            .variant_set = {"shdancer", "shdancer1", "shdancerj"},
            .variant_name = {"World", "US", "Japan"},
            .variant_board = {S18_ROMBOARD_SHADOW, S18_ROMBOARD_SHADOW, S18_ROMBOARD_SHADOW},
            .nvariants = 3,
            .files = files_shdancer,
            .nfiles = N(files_shdancer),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x40000,
                    [S18_R_MAIN_ODD] = 0x40000,
                    [S18_R_TILES] = 0xc0000,
                    [S18_R_SPRITES_EVEN] = 0x100000,
                    [S18_R_SPRITES_ODD] = 0x100000,
                    [S18_R_SOUND] = 0x200000,
                },
            .workram_size = 0x4000,
            .dips = dips_shdancer,
            .ndips = N(dips_shdancer),
            /* 1 coin 1 credit; 1 credit to start, demo sounds on, 3 lives,
             * normal, 3:00; the locomotive's flashes left out */
            .dsw = {0xff, 0xfd, S18_OPT_NO_BOSS_FLASH},
            .nbuttons = 3, /* shuriken, jump, ninja magic */
        },
    [S18_SET_ASTORM] =
        {
            .title = "Alien Storm",
            .folder = "ASTORM",
            .mameset = "astorm",
            .variant_set = {"astorm3d", "astormud", "astormjd"},
            .variant_name = {"World", "US", "Japan"},
            .variant_board = {S18_ROMBOARD_5874, S18_ROMBOARD_5874, S18_ROMBOARD_5874},
            .nvariants = 3,
            .files = files_astorm,
            .nfiles = N(files_astorm),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x40000,
                    [S18_R_MAIN_ODD] = 0x40000,
                    [S18_R_TILES] = 0xc0000,
                    [S18_R_SPRITES_EVEN] = 0x100000,
                    [S18_R_SPRITES_ODD] = 0x100000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map = {[S18_BANKS_TILES] = tiles_map_astorm},
            .workram_size = 0x4000,
            .flashing = 1,
            .dips = dips_astorm,
            .ndips = N(dips_astorm),
            /* 1 coin 1 credit; 1 credit to start, demo sounds on, normal */
            .dsw = {0xff, 0xfd},
            .nbuttons = 3,
            /* Coin Chutes: one for each player */
            .dsw2_fixed_mask = 0x20,
            .variant_dsw2_fixed = {0x20, 0x20, 0x20},
            .variant_coin1 = {0x80, 0x80}, /* three-player cabinets */
        },
    [S18_SET_BLOXEED] =
        {
            .title = "Bloxeed",
            .folder = "BLOXEED",
            .mameset = "bloxeed",
            .variant_set = {"bloxeedd"},
            .variant_name = {"Japan"},
            .variant_board = {S18_ROMBOARD_5874},
            .nvariants = 1,
            .files = files_bloxeed,
            .nfiles = N(files_bloxeed),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x20000,
                    [S18_R_MAIN_ODD] = 0x20000,
                    [S18_R_TILES] = 0x30000,
                    [S18_R_SPRITES_EVEN] = 0x10000,
                    [S18_R_SPRITES_ODD] = 0x10000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map = {[S18_BANKS_MAIN] = main_map_bloxeed},
            .workram_size = 0x4000,
            .gain = 288,
            .dips = dips_bloxeed,
            .ndips = N(dips_bloxeed),
            /* VS mode, demo sounds on, 3 lines a level, normal, not at high speed */
            .dsw = {0xff, 0x7d},
            .nbuttons = 1,
        },
    [S18_SET_CLTCHITR] =
        {
            .title = "Clutch Hitter",
            .folder = "CLTCHITR",
            .mameset = "cltchitr",
            .variant_set = {"cltchitrd", "cltchitrjd"},
            .variant_name = {"US", "Japan"},
            .variant_board = {S18_ROMBOARD_5987, S18_ROMBOARD_5987},
            .nvariants = 2,
            .files = files_cltchitr,
            .nfiles = N(files_cltchitr),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x80000,
                    [S18_R_MAIN_ODD] = 0x80000,
                    [S18_R_TILES] = 0x180000,
                    [S18_R_SPRITES_EVEN] = 0x300000,
                    [S18_R_SPRITES_ODD] = 0x300000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map =
                {
                    [S18_BANKS_MAIN] = main_map_cltchitr,
                    [S18_BANKS_TILES] = tiles_map_cltchitr,
                    [S18_BANKS_SPRITES] = sprites_map_cltchitr,
                },
            .workram_size = 0x4000,
            .flashing = 1,
            .gain = 640,
            .dips = dips_cltchitr,
            .ndips = N(dips_cltchitr),
            .dsw = {0xff, 0xfd},
            .nbuttons = 3,
            .variant_region_size = sizes_cltchitr,
        },
    [S18_SET_DDCREW] =
        {
            .title = "D. D. Crew",
            .folder = "DDCREW",
            .mameset = "ddcrew",
            .variant_set = {"ddcrew2d", "ddcrewj2d", "ddcrewd", "ddcrew1d", "ddcrewud", "ddcrewjd"},
            .variant_name = {"World", "Japan", "World 3P", "World 4P", "US 4P", "Japan 4P"},
            .variant_board = {S18_ROMBOARD_5987, S18_ROMBOARD_5987, S18_ROMBOARD_5987, S18_ROMBOARD_5987, S18_ROMBOARD_5987, S18_ROMBOARD_5987},
            .nvariants = 6,
            .files = files_ddcrew,
            .nfiles = N(files_ddcrew),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x80000,
                    [S18_R_MAIN_ODD] = 0x80000,
                    [S18_R_TILES] = 0xc0000,
                    [S18_R_SPRITES_EVEN] = 0x400000,
                    [S18_R_SPRITES_ODD] = 0x400000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map =
                {
                    [S18_BANKS_MAIN] = main_map_ddcrew,
                    [S18_BANKS_TILES] = tiles_map_ddcrew,
                    [S18_BANKS_SPRITES] = sprites_map_ddcrew,
                },
            .workram_size = 0x4000,
            .flashing = 1,
            .gain = 248,
            .dips = dips_ddcrew,
            .ndips = N(dips_ddcrew),
            .dsw = {0xff, 0xf7},
            .nbuttons = 2, /* attack, jump; the third is never read */
            /* Coin Chute: common */
            .dsw2_fixed_mask = 0x04,
            .variant_dsw2_fixed = {0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
        },
    [S18_SET_DESERTBR] =
        {
            .title = "Desert Breaker",
            .folder = "DESERTBR",
            .mameset = "desertbr",
            .variant_set = {"desertbrd", "desertbrjd"},
            .variant_name = {"World", "Japan"},
            .variant_board = {S18_ROMBOARD_5987, S18_ROMBOARD_5987},
            .nvariants = 2,
            .files = files_desertbr,
            .nfiles = N(files_desertbr),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x100000,
                    [S18_R_MAIN_ODD] = 0x100000,
                    [S18_R_TILES] = 0x300000,
                    [S18_R_SPRITES_EVEN] = 0x400000,
                    [S18_R_SPRITES_ODD] = 0x400000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map =
                {
                    [S18_BANKS_MAIN] = main_map_desertbr,
                    [S18_BANKS_TILES] = tiles_map_desertbr,
                    [S18_BANKS_SPRITES] = sprites_map_desertbr,
                },
            .workram_size = 0x4000,
            .flashing = 1,
            .gain = 320,
            .dips = dips_desertbr,
            .ndips = N(dips_desertbr),
            .dsw = {0xff, 0xf5},
            .nbuttons = 3,
            .rot = S18_ROT270,
            /* Play Mode: 2 players; Coin Chute: common; Start Button: used */
            .dsw2_fixed_mask = 0x38,
            .variant_dsw2_fixed = {0x30, 0x30},
        },
    [S18_SET_HAMAWAY] =
        {
            .title = "Hammer Away",
            .folder = "HAMAWAY",
            .mameset = "hamaway",
            .variant_set = {"hamaway"},
            .variant_name = {"Japan, prototype"},
            .variant_board = {S18_ROMBOARD_7525},
            .nvariants = 1,
            .files = files_hamaway,
            .nfiles = N(files_hamaway),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x80000,
                    [S18_R_MAIN_ODD] = 0x80000,
                    [S18_R_TILES] = 0x180000,
                    [S18_R_SPRITES_EVEN] = 0x100000,
                    [S18_R_SPRITES_ODD] = 0x100000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map =
                {
                    [S18_BANKS_MAIN] = main_map_hamaway,
                    [S18_BANKS_TILES] = tiles_map_hamaway,
                    [S18_BANKS_SPRITES] = sprites_map_hamaway,
                },
            .workram_size = 0x4000,
            .flashing = 1,
            .gain = 100,
            .dips = dips_hamaway,
            .ndips = N(dips_hamaway),
            .dsw = {0xff, 0xbf},
            .nbuttons = 3, /* guns with missiles, guns, homing missile */
            .rot = S18_ROT90,
        },
    [S18_SET_LGHOST] =
        {
            .title = "Laser Ghost",
            .folder = "LGHOST",
            .mameset = "lghost",
            .variant_set = {"lghostd", "lghostud"},
            .variant_name = {"World", "US"},
            .variant_board = {S18_ROMBOARD_5987, S18_ROMBOARD_5987},
            .nvariants = 2,
            .files = files_lghost,
            .nfiles = N(files_lghost),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x80000,
                    [S18_R_MAIN_ODD] = 0x80000,
                    [S18_R_TILES] = 0xc0000,
                    [S18_R_SPRITES_EVEN] = 0x400000,
                    [S18_R_SPRITES_ODD] = 0x400000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map = {[S18_BANKS_TILES] = tiles_map_lghost, [S18_BANKS_SPRITES] = sprites_map_lghost},
            .workram_size = 0x4000,
            .flashing = 1,
            .gain = 168,
            .dips = dips_lghost,
            .ndips = N(dips_lghost),
            .dsw = {0xff, 0xfd},
            .nbuttons = 2,
            .controls = S18_CTL_GUN,
            /* Coin Chute: one for each player */
            .dsw2_fixed_mask = 0x40,
            .variant_dsw2_fixed = {0x40, 0x40},
        },
    [S18_SET_WWALLYJ] =
        {
            .title = "Wally wo Sagase!",
            .folder = "WWALLYJ",
            .mameset = "wwallyj",
            .variant_set = {"wwallyjd", "wwallyjad"},
            .variant_name = {"Japan, rev. B", "Japan, rev. A"},
            .variant_board = {S18_ROMBOARD_5987, S18_ROMBOARD_5987},
            .nvariants = 2,
            .files = files_wwallyj,
            .nfiles = N(files_wwallyj),
            .region_size =
                {
                    [S18_R_MAIN_EVEN] = 0x40000,
                    [S18_R_MAIN_ODD] = 0x40000,
                    [S18_R_TILES] = 0xc0000,
                    [S18_R_SPRITES_EVEN] = 0x280000,
                    [S18_R_SPRITES_ODD] = 0x280000,
                    [S18_R_SOUND] = 0x200000,
                },
            .bank_map = {[S18_BANKS_SPRITES] = sprites_map_wwallyj},
            .workram_size = 0x4000,
            .flashing = 1,
            .gain = 168,
            .dips = dips_wwallyj,
            .ndips = N(dips_wwallyj),
            .dsw = {0xff, 0xfd},
            .nbuttons = 1,
            .controls = S18_CTL_BALL,
            /* Coin Chute: common */
            .dsw2_fixed_mask = 0x04,
            .variant_dsw2_fixed = {0x04, 0x04},
        },
};

uint32_t s18_region_size(s18_set_id_t set, int variant, int region)
{
    const s18_set_info_t *s = &s18_sets[set];
    if (s->variant_region_size && variant >= 0 && variant < s->nvariants)
        return s->variant_region_size[variant][region];
    return s->region_size[region];
}

int s18_banks(s18_set_id_t set, int variant, int kind, int *kept)
{
    static const struct
    {
        uint8_t region;
        uint32_t size; /* of a bank, in the region as s18_region_size has it */
    } banks[S18_BANKS_COUNT] = {
        [S18_BANKS_MAIN] = {S18_R_MAIN_EVEN, 0x8000},
        [S18_BANKS_TILES] = {S18_R_TILES, 0x6000},
        [S18_BANKS_SPRITES] = {S18_R_SPRITES_EVEN, 0x8000},
    };
    const int n = (int)(s18_region_size(set, variant, banks[kind].region) / banks[kind].size);
    if (kept)
    {
        const uint8_t *map = s18_sets[set].bank_map[kind];
        *kept = n;
        if (map)
        {
            *kept = 0;
            for (int b = 0; b < n; b++)
                if (map[b] >= *kept)
                    *kept = map[b] + 1;
        }
    }
    return n;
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
