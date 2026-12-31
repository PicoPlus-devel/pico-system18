/*
 * Build glue shared by the System 18 core. The core has no Pico
 * dependencies, so the same sources build for the board and for the host
 * harness in hosttest/. On the board the hot paths go to SRAM.
 *
 * So do the tables they read: S18_RAM_DATA, the SDK's __not_in_flash (not
 * merely leaving out const: GCC puts a table that is never written in flash
 * all the same). Flash is read through the XIP cache, which the ROMs in PSRAM
 * and core1's sound code compete for; a table there misses all the time, and
 * each miss waits for the QSPI bus. The same goes for library calls (memset,
 * memcpy, 64-bit division), which live in flash: the hot paths use loops.
 *
 * From pico-contra's ct_port.h (from pico-ddragon's and pico-salamander's).
 */
#ifndef S18_PORT_H
#define S18_PORT_H

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#include "pico.h"
#define S18_HOT(f) __not_in_flash_func(f)
#define S18_RAM_DATA __not_in_flash("ra")
/* for const tables: a section of their own, as a read-only and a writable
 * object cannot share one */
#define S18_RAM_CONST __not_in_flash("raro")
#else
#define S18_HOT(f) f
#define S18_RAM_DATA
#define S18_RAM_CONST
#endif

#include <stdint.h>

/* a word at any address: the Cortex-M33 reads and writes those in SRAM */
typedef struct
{
    uint32_t v;
} __attribute__((packed, may_alias)) s18_word_t;
#define S18_WORD(p) (((s18_word_t *)(p))->v)

/* four bytes at once: v's where those of key are not 0, else old's */
static inline uint32_t s18_over4(uint32_t v, uint32_t key, uint32_t old)
{
#if defined(__ARM_FEATURE_SIMD32) && __ARM_FEATURE_SIMD32
    uint32_t r;
    __asm("uadd8 %0, %2, %4\n\tsel %0, %1, %3" : "=&r"(r) : "r"(v), "r"(key), "r"(old), "r"(0xffffffffu) : "cc");
    return r;
#else
    const uint32_t mask = (((((key & 0x7f7f7f7fu) + 0x7f7f7f7fu) | key) & 0x80808080u) >> 7) * 0xffu;
    return (v & mask) | (old & ~mask);
#endif
}

/* whether none of the four bytes is 0 */
static inline int s18_all4(uint32_t v)
{
    return ((v - 0x01010101u) & ~v & 0x80808080u) == 0;
}

/* the 8751 core's tables (mcs51.c) */
#define S18_RODATA S18_RAM_CONST

/* The Z80 core (z80.c, 80 KB of code) runs from flash unless the build asks
 * for SRAM. */
#if S18_Z80_IN_SRAM
#define S18_Z80_HOT(f) S18_HOT(f)
#else
#define S18_Z80_HOT(f) f
#endif

#endif
