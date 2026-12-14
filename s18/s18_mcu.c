/*
 * The 8751 MCU of Moonwalker (315-5437); see s18_mcu.h. The CPU is MAME's
 * MCS-51 core in C (mcs51.c), wired as MAME's
 * segas18_state::system18_i8751 (license BSD-3-Clause, Aaron Giles):
 *   - its external data space (MOVX), the low 8 bits only: 00-1f the
 *     315-5195's registers, the rest reads FF;
 *   - no ports (reads FF; System 16B's SERVICE read and 68000 stall on
 *     port 1 are not wired here);
 *   - INT0: the vblank; INT1: the mapper's interrupt, raised by a reply of
 *     the sound board and lowered by the read of mapper register 3.
 * At 8 MHz: 11649 machine cycles a frame, run in turn with the 68000
 * (s18.c), MAME's 1/6000 s quantum.
 *
 * The loop skip (mcs51.c's loop_check) with the board's part: the board
 * state is the mapper's registers; the reads from outside are the 68000's
 * words the mapper's transfers read and port 1. When the 8751's loop is
 * found to repeat (the Altered Beast 8751 reads two words of the 68000's
 * work RAM through the mapper, over and over, until a sound command comes:
 * 105 cycles a turn, a slice is 111), it waits instead of running: its
 * slices are only counted, each after a check that those words and inputs
 * still read the same (the 8751 only sees the 68000's memory in its own
 * slices). It is brought up to date (catch_up: the whole turns at once, the
 * rest stepped, its reads from outside given the values of its slices)
 * when that check fails, at the vblank, and before the 68000 reads or
 * writes the mapper's registers; the 68000's spin detector is told of a
 * change in every slice, as the 8751's register writes would. Exact: the
 * same states, at the same 68000 cycles, as stepping every slice.
 */
#include "s18_mcu.h"

#include <string.h>

#include "s18_internal.h"
#include "s18_bus.h"
#include "mcs51.h"

static mcs51_t S18_RAM_DATA mcu;
/* its program (4 KB on the i8751), from PSRAM into SRAM */
static uint8_t S18_RAM_DATA mcu_rom[0x1000];
static int present;
/* the 8751's machine cycle of the frame its last run was given up to: it is
 * at mcu_base - icount (its overshoot carried in icount) */
static int32_t mcu_base;

/* The loop skip: what the 8751 read from outside since the snapshot (a
 * 68000 address, or PORT_KEY | port, and the value), and the waiting. */
#define LOOP_READS 4
#define PORT_KEY 0x80000000u
typedef struct
{
    uint32_t key[LOOP_READS];
    uint16_t value[LOOP_READS];
    uint8_t n;
    uint8_t waiting; /* the 8751 waits in its loop, owing `owed` cycles */
    uint8_t replay;  /* catch_up: reads from outside come from the record */
    int32_t period;
    int32_t owed;
} loop_state_t;
static loop_state_t S18_RAM_DATA loop;

static void S18_HOT(note_read)(uint32_t key, uint16_t value)
{
    for (int i = 0; i < loop.n; i++)
        if (loop.key[i] == key)
        {
            if (loop.value[i] != value)
                mcu.effects++; /* it changed within the turn */
            return;
        }
    if (loop.n == LOOP_READS)
    {
        mcu.effects++;
        return;
    }
    loop.key[loop.n] = key;
    loop.value[loop.n++] = value;
}

static int S18_HOT(recorded)(uint32_t key, uint16_t *value)
{
    for (int i = 0; i < loop.n; i++)
        if (loop.key[i] == key)
        {
            *value = loop.value[i];
            return 1;
        }
    return 0;
}

/* the 68000 address of the mapper's transfer from its memory */
static uint32_t transfer_addr(void)
{
    return (((uint32_t)m.mapper[0x07] << 17) | ((uint32_t)m.mapper[0x08] << 9) | ((uint32_t)m.mapper[0x09] << 1)) &
           0xffffff;
}

static uint8_t S18_HOT(xdata_r)(void *user, uint16_t addr)
{
    (void)user;
    addr &= 0xff;
    if (addr < 0x20)
        return s18_mapper_read_mcu(addr);
    return 0xff;
}

static void S18_HOT(xdata_w)(void *user, uint16_t addr, uint8_t data)
{
    (void)user;
    addr &= 0xff;
    if (addr >= 0x20)
        return;
    if (addr == 0x05 && data == 0x02)
    {
        /* a word of the 68000's memory into registers 0 and 1 */
        const uint32_t a = transfer_addr();
        uint16_t w;
        if (loop.replay && recorded(a, &w))
        {
            m.mapper[0x05] = data;
            m.mapper[0x00] = (uint8_t)(w >> 8);
            m.mapper[0x01] = (uint8_t)w;
            s18_m68k_changes++;
            return;
        }
        s18_mapper_write(addr, data);
        if (!s18_rd[a >> 16].ptr)
            mcu.effects++; /* not plain memory: the read may do something */
        else
            note_read(a, (uint16_t)((m.mapper[0x00] << 8) | m.mapper[0x01]));
        return;
    }
    if (s18_mapper_write(addr, data))
        mcu.effects++;
}

/* System 18 wires none of the 8751's ports (MAME's system18_i8751 maps
 * only its data space): reads give FF, writes go nowhere. */
static uint8_t S18_HOT(port_r)(void *user, int port)
{
    (void)user;
    (void)port;
    return 0xff;
}

static void S18_HOT(port_w)(void *user, int port, uint8_t data)
{
    (void)user;
    (void)port;
    (void)data;
}

static int S18_HOT(ext_state)(void *user, uint8_t *buf)
{
    (void)user;
    memcpy(buf, m.mapper, sizeof(m.mapper));
    return (int)sizeof(m.mapper);
}

static void S18_HOT(loop_begin)(void *user)
{
    (void)user;
    loop.n = 0;
}

static int S18_HOT(loop_found)(void *user, int period)
{
    (void)user;
    loop.period = period;
    loop.owed = 0;
    loop.waiting = 1;
    return 1;
}

/* the 8751's reads from outside still read as recorded */
static int S18_HOT(reads_same)(void)
{
    for (int i = 0; i < loop.n; i++)
    {
        const uint32_t k = loop.key[i];
        const unsigned v = (k & PORT_KEY) ? s18_service_port() : s18_m68k_read16(k);
        if (v != loop.value[i])
            return 0;
    }
    return 1;
}

/* the waiting 8751 brought up to date: at its loop's start with icount
 * cycles to run, the whole turns at once, then the rest stepped */
static void S18_HOT(catch_up)(void)
{
    S18_PROF_START(t0);
    loop.waiting = 0;
    mcu.icount += loop.owed;
    mcu.clock += (uint32_t)loop.owed;
    loop.owed = 0;
    const int k = (mcu.icount - 1) / loop.period;
    if (k > 0)
        mcs51_burn(&mcu, k * loop.period); /* else all of it is stepped */
    loop.replay = 1;
    mcu.loop_off = 1;
    mcs51_run(&mcu, 0);
    loop.replay = 0;
    mcu.loop_off = 0;
    mcu.loop_valid = 0;
    S18_PROF_ADD(7, t0);
}

void s18_mcu_start(const uint8_t *rom, uint32_t size)
{
    present = rom != NULL;
    if (!present)
        return;
    if (size > sizeof(mcu_rom))
        size = sizeof(mcu_rom);
    memcpy(mcu_rom, rom, size);
    mcs51_init(&mcu, mcu_rom, size);
    mcu.xdata_r = xdata_r;
    mcu.xdata_w = xdata_w;
    mcu.port_r = port_r;
    mcu.port_w = port_w;
    mcu.user = NULL;
    mcu.ext_state = ext_state;
    mcu.loop_begin = loop_begin;
    mcu.loop_found = loop_found;
}

void s18_mcu_reset(void)
{
    mcu_base = 0;
    memset(&loop, 0, sizeof(loop));
    if (present)
        mcs51_reset(&mcu);
}

void s18_mcu_frame_start(void)
{
    if (present)
        mcu_base -= S18_MCU_PER_FRAME;
}

void S18_HOT(s18_mcu_run_to)(uint32_t main_cycle)
{
    if (!present)
        return;
    const int32_t target = (int32_t)(((uint64_t)main_cycle * S18_MCU_PER_FRAME) / S18_MAIN_PER_FRAME);
    if (target <= mcu_base)
        return;
    if (loop.waiting)
    {
        if (reads_same())
        {
            loop.owed += target - mcu_base;
            mcu_base = target;
            s18_m68k_changes++; /* the slice's register writes */
            return;
        }
        catch_up();
    }
    S18_PROF_START(t0);
    mcs51_run(&mcu, target - mcu_base);
    mcu_base = target;
    S18_PROF_ADD(7, t0);
}

void S18_HOT(s18_mcu_sync)(int write)
{
    if (!present)
        return;
    if (loop.waiting)
        catch_up();
    if (write)
        mcu.effects++;
}

void s18_mcu_set_vblank(int state)
{
    if (present)
    {
        if (loop.waiting)
            catch_up();
        mcu.effects++;
        mcs51_set_irq_line(&mcu, MCS51_INT0_LINE, state);
        if (state)
            m.stats.mcu_irqs++;
    }
}

void s18_mcu_set_int(int state)
{
    if (present)
    {
        if (loop.waiting)
            catch_up();
        mcu.effects++;
        mcs51_set_irq_line(&mcu, MCS51_INT1_LINE, state);
    }
}

/* from the 8751's own MOVX too: not waiting then */
void s18_mcu_clear_int(void)
{
    s18_mcu_set_int(0);
}

uint32_t s18_mcu_pc(void)
{
    return present ? mcs51_get_pc(&mcu) : 0;
}
