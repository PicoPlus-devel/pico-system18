/*
 * Sega System 18: the 68000's side of the board, the 315-5195 memory mapper,
 * the 315-5296 I/O chip and the frame, after MAME's sega/segas18.cpp,
 * sega/315_5195.cpp and sega/315_5296.cpp (license BSD-3-Clause,
 * copyright-holders Aaron Giles; 315_5296: hap).
 *
 * The 315-5195 sits between the 68000 and everything else. The game
 * programs it through its registers (the low byte of any address nothing
 * else answers): 8 regions, each at a base and of a size it sets (64 KB to
 * 2 MB), which the board wires to (MAME's segas18_state::memory_mapper; the
 * ROM board decides about the first three):
 *   0  the first ROM, 512 KB
 *   1  the second ROM, 512 KB (171-5874, none on Moonwalker; 171-5987 and
 *      837-7525, where writes set the tile and sprite banks), or the VDP's
 *      ports (Shadow Dancer's board)
 *   2  the VDP's ports, or nothing (Shadow Dancer's)
 *   3  the work RAM, 16 KB
 *   4  the sprite RAM, 2 KB
 *   5  the tile RAM, 64 KB, then the text RAM, 4 KB
 *   6  the palette, 4 KB
 *   7  the I/O, 16 KB: the 315-5296 (inputs, DIP switches, the video
 *      control and the tile banks), the special ports, the VDP mixing latch
 * The lower region wins where two overlap. The mapper's other registers:
 *   02  b0-1 both set hold the 68000 in reset
 *   03  the sound latch (the sound CPU's interrupt)
 *   04  an interrupt to the 68000 (its level the inverted low 3 bits)
 *   05  1: a word from 00-01 to the address in 0a-0c; 2: a word from the
 *       address in 07-09 into 00-01 (how the 8751 reaches the 68000's memory)
 *   10-1f  the regions' sizes and bases
 *
 * Interrupts: without the 8751, IRQ4 at the start of vblank (held until
 * taken); with it, the 8751 has the vblank on its INT0 and raises the
 * 68000's interrupts through the mapper.
 *
 * The main CPU only writes to the sound board (the latch), so the sound
 * board runs afterwards, from the events of the frame (s18_sound.c). The
 * 8751 and the 68000 reach each other through the mapper, so they run in
 * turn in slices of 1/6000 s (MAME's quantum for them). The frame is split
 * at line 261, where the tilemaps latch their scroll and page registers.
 */
#include "s18_internal.h"

#include "s18_bus.h"
#include "s18_mcu.h"
#include "s18_vdp.h"
#include "m68k.h"

s18_t m = {.set = -1};

s18_page_t s18_rd[256];
s18_wpage_t s18_wr[256];
const uint16_t *s18_fetch_page[256];

/* what is not mapped executes as zeros (flash) */
static const uint16_t zero_page[2048];

/* The 4 KB pages of the program ROM kept in SRAM, by their offset in the
 * ROM, in order of how much they are read (the host harness's --profile).
 * None: the games' programs are spread over too many pages (the four most run
 * hold 73% of Alien Storm's instructions), and the sound board needs the room. */
#define NHOT_MAX 8
static const uint8_t hot_pages[S18_SET_COUNT][NHOT_MAX] = {{0}};
static const uint8_t nhot[S18_SET_COUNT] = {0};
static uint16_t *hot_copy[128]; /* by ROM offset / 4 KB: the SRAM copy, or NULL */

#if S18_FRAME_STATS
uint32_t s18_prof[S18_NPROF];
#endif

/* the 68000's cycles of this frame run so far (the last frame's overshoot
 * included) */
static int32_t done;
static int32_t debt;
/* the 68000 held in reset by the mapper, or stalled by the 8751 (MAME's
 * spin_68k_w): its cycles pass without it running */
static uint8_t in_reset;
static int32_t stall;
/* the 68000's interrupt lines (bit n: level n), each held until taken */
static uint8_t irq_lines;

uint32_t S18_HOT(s18_main_cycle_now)(void)
{
    int32_t cycle = done + m68k_cycles_run();
    if (cycle < 0)
        cycle = 0;
    return (uint32_t)cycle;
}

static void S18_HOT(update_irq)(void)
{
    int level = 0;
    for (int l = 7; l > 0; l--)
        if (irq_lines & (1 << l))
        {
            level = l;
            break;
        }
    m68k_set_irq((unsigned)level);
}

/* MAME's HOLD_LINE: a line is released when the CPU takes it */
int S18_HOT(s18_m68k_int_ack)(int level)
{
    irq_lines &= (uint8_t) ~(1 << level);
    update_irq();
    return M68K_INT_ACK_AUTOVECTOR;
}

static void S18_HOT(add_event)(uint8_t kind, uint8_t value)
{
    if (m.nevents >= S18_MAX_EVENTS)
    {
        m.stats.events_dropped++;
        return;
    }
    s18_event_t *e = &m.events[m.nevents++];
    e->cycle = s18_main_cycle_now();
    if (e->cycle >= S18_MAIN_PER_FRAME)
        e->cycle = S18_MAIN_PER_FRAME - 1;
    e->kind = kind;
    e->value = value;
}

/* ---------------------------------------------------------------------------
 * The 315-5195's regions: the page tables
 * ------------------------------------------------------------------------ */

static const uint16_t *rom_words(void)
{
    return (const uint16_t *)m.part[S18_P_MAIN];
}

static uint32_t region_mask(int index)
{
    static const uint32_t size_masks[4] = {0x00ffff, 0x01ffff, 0x07ffff, 0x1fffff};
    return size_masks[m.mapper[0x10 + 2 * index] & 3];
}

/* MAME's compute_region and install with mirroring, a 64 KB page at a time:
 * `length` bytes at `offset` of region `index`, mirrored where `mirror` has
 * bits, reached through `base` words (RAM) or none (a handler). */
static void install(int index, uint32_t offset, uint32_t length, uint32_t mirror, const uint16_t *base,
                    uint32_t base_size, int rtype, int wtype, int writable)
{
    const uint32_t size_mask = region_mask(index);
    const uint32_t rbase = ((uint32_t)m.mapper[0x11 + 2 * index] << 16) & ~size_mask;
    const uint32_t mir = mirror & size_mask;
    const uint32_t s0 = offset & size_mask;
    const uint32_t e0 = s0 + (length - 1 < size_mask ? length - 1 : size_mask);
    for (uint32_t wo = 0; wo <= size_mask; wo += 0x10000)
    {
        const uint32_t page = ((rbase + wo) >> 16) & 0xff;
        uint32_t off, mask;
        if (length >= 0x10000)
        {
            const uint32_t w = wo & ~mir;
            if (w < s0 || w > e0)
                continue;
            off = w - s0;
            mask = 0xffff;
        }
        else
        {
            if (((wo & ~mir) & ~0xffffu) != (s0 & ~0xffffu))
                continue;
            off = 0;
            mask = length - 1;
        }
        if (base && off >= base_size)
            continue;
        if (rtype >= 0)
        {
            s18_rd[page].type = (uint8_t)rtype;
            s18_rd[page].ptr = base ? base + off / 2 : NULL;
            s18_rd[page].mask = mask;
        }
        if (wtype >= 0)
        {
            s18_wr[page].type = (uint8_t)wtype;
            s18_wr[page].ptr = (base && writable) ? (uint16_t *)(base + off / 2) : NULL;
            s18_wr[page].mask = mask;
        }
    }
}

/* the 64 KB of the program at `ofs` of its region, or NULL past its end */
static const uint16_t *rom_page(uint32_t ofs)
{
    const int page = (int)(ofs >> 16);
    if (page >= s18_banks((s18_set_id_t)m.set, m.variant, S18_BANKS_MAIN, NULL))
        return NULL;
    const uint8_t *map = s18_sets[m.set].bank_map[S18_BANKS_MAIN];
    return rom_words() + (map ? map[page] : page) * 0x8000;
}

/* MAME's map_as_rom: `length` bytes (64 KB or more) of the program from
 * rgnoffset on; what a write does there (wtype) is the ROM board's, also
 * past the end of the ROM (Wally sets its banks there), where a read finds
 * what was there. */
static void install_rom(int index, uint32_t length, uint32_t mirror, uint32_t rgnoffset, int wtype)
{
    const uint32_t size_mask = region_mask(index);
    const uint32_t rbase = ((uint32_t)m.mapper[0x11 + 2 * index] << 16) & ~size_mask;
    for (uint32_t wo = 0; wo <= size_mask; wo += 0x10000)
    {
        const uint32_t off = wo & ~(mirror & size_mask);
        if (off >= length)
            continue;
        const uint16_t *ptr = rom_page(rgnoffset + off);
        const uint32_t page = ((rbase + wo) >> 16) & 0xff;
        if (ptr)
        {
            s18_rd[page].type = S18_PG_ROM;
            s18_rd[page].ptr = ptr;
            s18_rd[page].mask = 0xffff;
        }
        s18_wr[page].type = (uint8_t)wtype;
        s18_wr[page].ptr = NULL;
        s18_wr[page].mask = 0xffff;
    }
}

static void install_ram(int index, uint32_t offset, uint32_t length, uint32_t mirror, uint16_t *ram, int type)
{
    install(index, offset, length, mirror, ram, length, type == S18_PG_RAM ? S18_PG_RAM : type,
            type == S18_PG_RAM ? S18_PG_RAM : type, type == S18_PG_RAM);
    if (type != S18_PG_RAM)
    {
        /* the palette: reads straight from RAM, writes through s18.c */
        install(index, offset, length, mirror, ram, length, S18_PG_RAM, -1, 0);
    }
}

/* MAME's segas18_state::memory_mapper */
static void map_region(int index)
{
    /* each half of the program: 512 KB, or 1 MB on a board with more (Desert
     * Breaker) */
    const uint32_t half =
        s18_banks((s18_set_id_t)m.set, m.variant, S18_BANKS_MAIN, NULL) > 16 ? 0x100000 : 0x80000;
    switch (index)
    {
    case 7: /* 16 KB of I/O: the 315-5296, the special ports, the VDP mixing */
        install(index, 0, 0x4000, 0xffc000, NULL, 0, S18_PG_IO, S18_PG_IO, 0);
        break;
    case 6: /* 4 KB of palette RAM */
        install_ram(index, 0, 0x1000, 0xfff000, m.palram, S18_PG_PALETTE);
        break;
    case 5: /* 64 KB of tile RAM, 4 KB of text RAM */
        install_ram(index, 0, 0x10000, 0xfe0000, m.tileram, S18_PG_RAM);
        install_ram(index, 0x10000, 0x1000, 0xfef000, m.textram, S18_PG_RAM);
        break;
    case 4: /* 2 KB of sprite RAM */
        install_ram(index, 0, 0x800, 0xfff800, m.sprram, S18_PG_RAM);
        break;
    case 3: /* 16 KB of work RAM */
        install_ram(index, 0, sizeof(m.workram), ~(uint32_t)(sizeof(m.workram) - 1), m.workram, S18_PG_RAM);
        break;
    case 2: /* the VDP's ports; nothing on Shadow Dancer's board */
        if (m.romboard != S18_ROMBOARD_SHADOW)
            install(index, 0, 0x10, 0xfffff0, NULL, 0, S18_PG_VDP, S18_PG_VDP, 0);
        break;
    case 1: /* the second half of the program (none on Moonwalker), where
             * writes set the tile and sprite banks on the newer ROM boards,
             * or the VDP's ports */
        if (m.romboard == S18_ROMBOARD_SHADOW)
            install(index, 0, 0x10, 0xfffff0, NULL, 0, S18_PG_VDP, S18_PG_VDP, 0);
        else
            install_rom(index, half, ~(half - 1) & 0xffffff, half,
                        m.romboard == S18_ROMBOARD_5874 ? S18_PG_NONE : S18_PG_BANKS);
        break;
    case 0:
        install_rom(index, half, ~(half - 1) & 0xffffff, 0, S18_PG_NONE);
        break;
    }
}

/* the fetch pages of the first megabyte from the read pages: ROM (or its
 * SRAM copy) and RAM of 4 KB or more; zeros for the rest */
static void rebuild_fetch(void)
{
    const uint16_t *rom = rom_words();
    const uint32_t rom_size = m.part_size[S18_P_MAIN];
    for (int page = 0; page < 16; page++)
    {
        const s18_page_t *p = &s18_rd[page];
        for (int sub = 0; sub < 16; sub++)
        {
            const uint16_t *f = zero_page;
            if (p->ptr && p->mask >= 0xfff)
            {
                f = p->ptr + ((uint32_t)(sub << 12) & p->mask) / 2;
                if (p->type == S18_PG_ROM && f >= rom && f < rom + rom_size / 2)
                {
                    const uint32_t ro = (uint32_t)(f - rom) * 2;
                    if ((ro >> 12) < 128 && hot_copy[ro >> 12])
                        f = hot_copy[ro >> 12];
                }
            }
            s18_fetch_page[page * 16 + sub] = f;
        }
    }
}

/* MAME's sega_315_5195_mapper_device::update_mapping */
static void update_mapping(void)
{
    for (int page = 0; page < 256; page++)
    {
        s18_rd[page].ptr = NULL;
        s18_rd[page].mask = 0xffff;
        s18_rd[page].type = S18_PG_MAPPER;
        s18_wr[page].ptr = NULL;
        s18_wr[page].mask = 0xffff;
        s18_wr[page].type = S18_PG_MAPPER;
    }
    for (int index = 7; index >= 0; index--)
        map_region(index);
    rebuild_fetch();
    m.stats.remaps++;
}

/* ---------------------------------------------------------------------------
 * The 315-5195's registers
 * ------------------------------------------------------------------------ */

static unsigned open_bus(void)
{
    return s18_m68k_fetch16(m68k_get_reg(NULL, M68K_REG_PC));
}

/* A word of the 68000's memory, for the mapper's transfers (register 5). */
static unsigned bus_read16(unsigned a)
{
    return s18_m68k_read16(a & 0xffffff);
}

static void bus_write16(unsigned a, unsigned v)
{
    s18_m68k_write16(a & 0xffffff, v);
}

/* the registers' reads; what is not a register: from the 68000 its open bus,
 * from the 8751 (an 8-bit space) FF */
static uint8_t S18_HOT(mapper_read)(unsigned offset, int mcu)
{
    offset &= 0x1f;
    switch (offset)
    {
    case 0x00:
    case 0x01:
        return m.mapper[offset];
    case 0x02:
        return (m.mapper[0x02] & 3) == 3 ? 0x00 : 0x0f;
    case 0x03:
        s18_mcu_clear_int(); /* MAME's mcu_int_callback(CLEAR_LINE) */
        s18_dbg[mcu ? S18_DBG_REPLY_READS_MCU : S18_DBG_REPLY_READS_68K]++;
        return m.from_sound; /* the sound board's reply (its port c0) */
    }
    return mcu ? 0xff : (uint8_t)open_bus();
}

uint8_t S18_HOT(s18_mapper_read)(unsigned offset)
{
    return mapper_read(offset, 0);
}

uint8_t S18_HOT(s18_mapper_read_mcu)(unsigned offset)
{
    return mapper_read(offset, 1);
}

int S18_HOT(s18_mapper_write)(unsigned offset, uint8_t data)
{
    offset &= 0x1f;
    const uint8_t old = m.mapper[offset];
    int effect = 0;
    m.mapper[offset] = data;
    m.stats.mapper_writes++;
    s18_m68k_changes++;
    switch (offset)
    {
    case 0x02:
        if ((old ^ data) & 3)
        {
            effect = 1;
            const int hold = (data & 3) == 3;
            if (in_reset && !hold)
                m68k_pulse_reset();
            in_reset = (uint8_t)hold;
            if (hold)
                m68k_end_timeslice();
        }
        break;
    case 0x03:
        effect = 1;
        m.to_sound = data;
        add_event(S18_EV_LATCH, data);
        m.stats.latch_writes++;
        break;
    case 0x04:
        if ((data & 7) != 7)
        {
            effect = 1;
            irq_lines = (uint8_t)(1 << (~data & 7));
            update_irq();
            m.stats.main_irqs++;
        }
        break;
    case 0x05:
        if (data == 0x01)
        {
            effect = 1;
            const unsigned addr = ((unsigned)m.mapper[0x0a] << 17) | ((unsigned)m.mapper[0x0b] << 9) |
                                  ((unsigned)m.mapper[0x0c] << 1);
            bus_write16(addr, (unsigned)(m.mapper[0x00] << 8) | m.mapper[0x01]);
        }
        else if (data == 0x02)
        {
            const unsigned addr = ((unsigned)m.mapper[0x07] << 17) | ((unsigned)m.mapper[0x08] << 9) |
                                  ((unsigned)m.mapper[0x09] << 1);
            const unsigned w = bus_read16(addr);
            m.mapper[0x00] = (uint8_t)(w >> 8);
            m.mapper[0x01] = (uint8_t)w;
        }
        break;
    default:
        if (offset >= 0x10 && old != data)
        {
            effect = 1;
            update_mapping();
        }
        break;
    }
    return effect;
}

static inline void combine(uint16_t *r, unsigned v, unsigned mask)
{
    *r = (uint16_t)((*r & ~mask) | (v & mask));
}

/* ---------------------------------------------------------------------------
 * The I/O: MAME's segas18_state::misc_io_r/w and sega_315_5296_device
 * ------------------------------------------------------------------------ */

uint32_t s18_dbg[S18_NDBG];

/* a player's port, active low (MAME's system18_generic): b0 button 1, b1
 * button 2, b2 button 3, b4 down, b5 up, b6 right, b7 left */
static uint8_t player_port(uint32_t p)
{
    uint8_t v = 0;
    if (p & S18_IN_B1)
        v |= 0x01;
    if (p & S18_IN_B2)
        v |= 0x02;
    if (p & S18_IN_B3)
        v |= 0x04;
    if (p & S18_IN_DOWN)
        v |= 0x10;
    if (p & S18_IN_UP)
        v |= 0x20;
    if (p & S18_IN_RIGHT)
        v |= 0x40;
    if (p & S18_IN_LEFT)
        v |= 0x80;
    return (uint8_t)~v;
}

/* Wally's one button */
#define BALL_BUTTONS (S18_IN_B1 | S18_IN_B2 | S18_IN_B3)

/* Laser Ghost's guns, all on the first port: b0 the left gun's trigger, b1 its
 * special weapon, b2 and b3 the middle gun's */
static uint8_t guns_port(void)
{
    const uint32_t in = m.inputs;
    uint8_t v = 0;
    if (in & (S18_IN_B1 | S18_IN_START1))
        v |= 0x01;
    if (in & (S18_IN_B2 | S18_IN_B3))
        v |= 0x02;
    if (in & (S18_IN_P2(S18_IN_B1) | S18_IN_START2))
        v |= 0x04;
    if (in & S18_IN_P2(S18_IN_B2 | S18_IN_B3))
        v |= 0x08;
    return (uint8_t)~v;
}

/* SERVICE: b0 coin 1 (b7 on the cabinets for three players), b1 coin 2, b2
 * test, b3 service, b4 start 1, b5 start 2 */
uint8_t S18_HOT(s18_service_port)(void)
{
    /* a game played with guns has no start buttons (the switches there give
     * free credits): START pulls the trigger */
    const uint32_t in = m.controls == S18_CTL_GUN ? m.inputs & ~(S18_IN_START1 | S18_IN_START2) : m.inputs;
    uint8_t v = 0;
    if (in & S18_IN_COIN1)
        v |= m.coin1;
    if (in & S18_IN_COIN2)
        v |= 0x02;
    if (in & S18_IN_SERVICE)
        v |= 0x08;
    if (in & S18_IN_START1)
        v |= 0x10;
    if (in & S18_IN_START2)
        v |= 0x20;
    return (uint8_t)~v;
}

/* DSW2 with the switches the set holds fixed (Moonwalker: 2 players, a
 * common coin chute) */
static uint8_t dsw2(void)
{
    const s18_set_info_t *si = &s18_sets[m.set];
    return (uint8_t)((m.dsw[S18_DIP_DSW2] & ~si->dsw2_fixed_mask) |
                     (si->variant_dsw2_fixed[m.variant] & si->dsw2_fixed_mask));
}

/* the 315-5296's input ports: A P1, B P2, C P3, E SERVICE, F COINAGE, G DSW
 * (D and H are outputs) */
static uint8_t io_port_in(int port)
{
    switch (port)
    {
    case 0:
        if (m.controls == S18_CTL_GUN)
            return guns_port();
        if (m.controls == S18_CTL_BALL)
            return (m.inputs & BALL_BUTTONS) ? 0xfe : 0xff;
        return player_port(m.inputs & 0x7f);
    case 1:
        if (m.controls == S18_CTL_GUN)
            return 0xff;
        if (m.controls == S18_CTL_BALL)
            return ((m.inputs >> 8) & BALL_BUTTONS) ? 0xfe : 0xff;
        return player_port((m.inputs >> 8) & 0x7f);
    case 4:
        return s18_service_port();
    case 5:
        return m.dsw[S18_DIP_DSW1];
    case 6:
        return dsw2();
    }
    return 0xff;
}

/* its output ports: D misc_outputs_w, H rom_5874_bank_w */
static void io_port_out(int port, uint8_t data)
{
    if (port == 3)
    {
        /* b6 low: grayscale, b5 flip (not emulated), b0-1 coin counters */
        m.grayscale = (data & 0x40) ? 0 : 1;
        m.flip = (data & 0x20) ? 1 : 0;
    }
    else if (port == 7 && (m.romboard == S18_ROMBOARD_5874 || m.romboard == S18_ROMBOARD_SHADOW))
    {
        /* the tile banks of 1024: banks 0-3 from the low nibble, 4-7 from
         * the high one */
        for (int i = 0; i < 4; i++)
        {
            s18_video_tile_bank(i, (data & 0xf) * 4 + i);
            s18_video_tile_bank(4 + i, ((data >> 4) & 0xf) * 4 + i);
        }
    }
}

/* A write to region 1 of the newer ROM boards (the word of 16): MAME's
 * rom_5987_bank_w and rom_837_7525_bank_w. */
static void banks_write(unsigned offset, unsigned v, unsigned mask)
{
    if (!(mask & 0xff))
        return;
    offset &= 0xf;
    v &= 0xff;
    if (m.romboard == S18_ROMBOARD_7525)
    {
        /* the tiles; the sprites have no banks */
        if (offset < 8)
        {
            v &= 0x9f;
            if (v & 0x80)
                v += 0x20;
            s18_video_tile_bank((int)offset, v & 0x3f);
        }
        return;
    }
    if (offset < 8)
        s18_video_tile_bank((int)offset, v);
    else
    {
        /* the sprites, two banks of 128 KB at a time; outside the ROM none:
         * 255, of which MAME's 8 bits keep 254 and 255 for the two */
        const unsigned nbanks = (unsigned)s18_banks((s18_set_id_t)m.set, m.variant, S18_BANKS_SPRITES, NULL) / 4;
        if (v >= nbanks)
            v = 255;
        m.sprite_bank[(offset - 8) * 2] = (uint8_t)(v * 2);
        m.sprite_bank[(offset - 8) * 2 + 1] = (uint8_t)(v * 2 + 1);
    }
}

/* its CNT pins: CNT1 the display, CNT2 the VDP */
static void io_cnt_out(uint8_t data)
{
    m.display_enable = (data >> 1) & 1;
    const uint8_t vdp = (data >> 2) & 1;
    if (vdp != m.vdp_enable)
        s18_dbg[S18_DBG_VDP_ENABLES]++;
    m.vdp_enable = vdp;
}

static uint8_t io5296_read(unsigned reg)
{
    reg &= 0x3f;
    switch (reg)
    {
    case 0x0: case 0x1: case 0x2: case 0x3: case 0x4: case 0x5: case 0x6: case 0x7:
        if ((m.io_dir >> reg) & 1)
            return m.io_latch[reg];
        return io_port_in((int)reg);
    case 0x8:
        return 'S';
    case 0x9:
        return 'E';
    case 0xa:
        return 'G';
    case 0xb:
        return 'A';
    case 0xc:
    case 0xe:
        return m.io_cnt;
    case 0xd:
    case 0xf:
        return m.io_dir;
    }
    return 0xff;
}

static void io5296_write(unsigned reg, uint8_t data)
{
    reg &= 0x3f;
    switch (reg)
    {
    case 0x0: case 0x1: case 0x2: case 0x3: case 0x4: case 0x5: case 0x6: case 0x7:
        if ((m.io_dir >> reg) & 1)
            io_port_out((int)reg, data);
        m.io_latch[reg] = data;
        break;
    case 0xe:
        io_cnt_out(data);
        m.io_cnt = data;
        break;
    case 0xf:
        for (int i = 0; i < 8; i++)
            if (((m.io_dir ^ data) >> i) & 1)
                io_port_out(i, ((data >> i) & 1) ? m.io_latch[i] : 0);
        m.io_dir = data;
        break;
    }
}

static void io5296_reset(void)
{
    m.io_dir = 0;
    memset(m.io_latch, 0, sizeof(m.io_latch));
    m.io_cnt = 0;
    for (int i = 0; i < 8; i++)
        io_port_out(i, 0);
    io_cnt_out(0);
}

/* offset: in words, of the 16 KB region */
static unsigned io_read(unsigned offset)
{
    offset &= 0x1fff;
    switch (offset & 0x1800)
    {
    case 0x0000:
    case 0x0800:
        return io5296_read(offset) | (open_bus() & 0xff00);
    case 0x1000: /* the special ports: SERVICE, COINAGE */
        return (offset & 1) ? m.dsw[S18_DIP_DSW1] : s18_service_port();
    }
    /* what a game adds at 3000-3fff */
    unsigned v;
    if (s18_controls_read(offset, &v))
        return v;
    if (m.romboard == S18_ROMBOARD_5987 && offset >= 0x1810 && offset <= 0x1812 && m.set == S18_SET_DDCREW)
        return 0xff; /* D. D. Crew for four players: an I8255 with the third and the fourth, not played */
    return open_bus();
}

static void io_write(unsigned offset, unsigned v, unsigned mask)
{
    offset &= 0x1fff;
    if (!(mask & 0xff))
        return;
    switch (offset & 0x1800)
    {
    case 0x0000:
    case 0x0800:
        io5296_write(offset, (uint8_t)v);
        break;
    case 0x1000: /* the VDP mixing latch */
        if ((uint8_t)v != m.vdp_mixing)
            s18_dbg[S18_DBG_MIX_WRITES]++;
        m.vdp_mixing = (uint8_t)v;
        s18_dbg[S18_DBG_MIX_LAST] = m.vdp_mixing;
        break;
    default:
        s18_controls_write(offset, v);
        break;
    }
}

/* ---------------------------------------------------------------------------
 * The VDP's ports (s18_vdp.c; its layer is drawn in phase 2)
 * ------------------------------------------------------------------------ */

uint8_t s18_dbg_vdpreg[24]; /* the registers, for the harness's summary */

static unsigned vdp_read(unsigned reg)
{
    s18_dbg[S18_DBG_VDP_READS]++;
    /* vblank: lines 224-261 are the first 38 lines of the frame */
    const uint32_t c = s18_main_cycle_now();
    const int vb = c < S18_LINE_CYCLES(S18_LINES - 224);
    const unsigned line = (unsigned)((c * (uint64_t)S18_LINES / S18_MAIN_PER_FRAME + 224) % S18_LINES);
    return s18_vdp_read(reg, vb, line);
}

static void vdp_write(unsigned reg, unsigned v, unsigned mask)
{
    s18_dbg[S18_DBG_VDP_WRITES]++;
    s18_vdp_write(reg, v, mask);
    memcpy(s18_dbg_vdpreg, s18_vdp_regs, sizeof(s18_dbg_vdpreg));
}

/* ---------------------------------------------------------------------------
 * The slow side of the bus
 * ------------------------------------------------------------------------ */

static unsigned S18_HOT(read_word)(unsigned a)
{
    switch (s18_rd[a >> 16].type)
    {
    case S18_PG_IO:
        s18_m68k_changes++;
        return io_read((a & 0x3fff) >> 1);
    case S18_PG_VDP:
        s18_m68k_changes++;
        return vdp_read((a & 0xf) >> 1);
    case S18_PG_MAPPER:
        s18_mcu_sync(0);
        return 0xff00 | s18_mapper_read(a >> 1);
    }
    return 0xffff;
}

unsigned S18_HOT(s18_m68k_read16_slow)(unsigned a)
{
    S18_PROF_START(t0);
    const unsigned w = read_word(a);
    S18_PROF_ADD(12, t0);
    return w;
}

unsigned S18_HOT(s18_m68k_read8_slow)(unsigned a)
{
    S18_PROF_START(t0);
    unsigned r;
    if (s18_rd[a >> 16].type == S18_PG_MAPPER)
    {
        s18_mcu_sync(0);
        r = (a & 1) ? s18_mapper_read(a >> 1) : 0xff;
    }
    else
    {
        const unsigned w = read_word(a & ~1u);
        r = (a & 1) ? (w & 0xff) : (w >> 8);
    }
    S18_PROF_ADD(12, t0);
    return r;
}

/* Shadow Dancer: while stage 2-4's locomotive takes hits, the game loads its
 * palettes in turn with its own colours, gray, all yellow and all black, at up
 * to 20 flashes a second over up to half the picture. Its vblank routine
 * copies them from the ROM in two loops, one for the tiles' palettes (A5:
 * past the 6 bytes of the block's descriptor) and one for the sprites' (A4:
 * past the long just read). Where the player turned the flashes off, the
 * yellow and the black ones are not written: the locomotive stays gray or
 * its own colour. Nothing else of the game changes. */
typedef struct
{
    uint16_t tile_loop, sprite_loop; /* the PCs of the loops' writes: one; 7 moves of 2 bytes */
    uint32_t desc;    /* the descriptors of the yellow and the black block, 6 bytes each */
    uint32_t sprites; /* the sprites' yellow and black palette, 28 bytes each */
} boss_flash_t;

static const boss_flash_t boss_flash[] = {
    {0x27f0, 0x282c, 0x2980a, 0x2b0a6}, /* shdancer */
    {0x27ea, 0x2826, 0x296b6, 0x2af52}, /* shdancer1 */
    {0x27ea, 0x2826, 0x297b8, 0x2b054}, /* shdancerj */
};

static int is_boss_flash(void)
{
    const boss_flash_t *f = &boss_flash[m.variant];
    const uint32_t pc = m68k_get_reg(NULL, M68K_REG_PPC);
    if (pc == f->tile_loop)
    {
        const uint32_t d = m68k_get_reg(NULL, M68K_REG_A5) - 6;
        return d == f->desc || d == f->desc + 6;
    }
    if (pc >= f->sprite_loop && pc < f->sprite_loop + 14u)
        return m68k_get_reg(NULL, M68K_REG_A4) - 4 - f->sprites < 56;
    return 0;
}

/* a write of 16 bits or 8 (mask: the byte lanes, 0xff00 the high one) */
static void S18_HOT(write_slow)(unsigned a, unsigned v, unsigned mask)
{
    const s18_wpage_t *w = &s18_wr[a >> 16];
    switch (w->type)
    {
    case S18_PG_PALETTE:
    {
        if ((m.dsw[S18_DIP_OPTS] & S18_OPT_NO_BOSS_FLASH) && m.set == S18_SET_SHDANCER && is_boss_flash())
            break;
        uint16_t *p = &m.palram[(a & 0xfff) >> 1];
        combine(p, v, mask);
        m.palette_dirty = 1;
        break;
    }
    case S18_PG_IO:
        s18_m68k_changes++;
        io_write((a & 0x3fff) >> 1, v, mask);
        break;
    case S18_PG_VDP:
        s18_m68k_changes++;
        vdp_write((a & 0xf) >> 1, v, mask);
        break;
    case S18_PG_BANKS:
        s18_m68k_changes++;
        banks_write((a & 0x1f) >> 1, v, mask);
        break;
    case S18_PG_MAPPER:
        if (mask & 0xff)
        {
            s18_mcu_sync(1);
            s18_mapper_write(a >> 1, (uint8_t)v);
        }
        break;
    }
}

void S18_HOT(s18_m68k_write16_slow)(unsigned a, unsigned v)
{
    S18_PROF_START(t0);
    write_slow(a, v & 0xffff, 0xffff);
    S18_PROF_ADD(12, t0);
}

void S18_HOT(s18_m68k_write8_slow)(unsigned a, unsigned v)
{
    S18_PROF_START(t0);
    v &= 0xff;
    if (a & 1)
        write_slow(a & ~1u, v, 0x00ff);
    else
        write_slow(a, v << 8, 0xff00);
    S18_PROF_ADD(12, t0);
}

/* ---------------------------------------------------------------------------
 * For the 8751 (s18_mcu.c)
 * ------------------------------------------------------------------------ */

void s18_m68k_stall(int32_t cycles)
{
    stall = cycles;
    m68k_end_timeslice();
}

/* ---------------------------------------------------------------------------
 * Life cycle
 * ------------------------------------------------------------------------ */

void s18_init(s18_fmt_t fmt, int samplerate)
{
    m.fmt = fmt;
    m.samplerate = samplerate;
    m.set = -1;
    for (int p = 0; p < 256; p++)
        s18_fetch_page[p] = zero_page;
    s18_video_init();
}

int s18_alloc(s18_alloc_fn fast, s18_alloc_fn slow)
{
    return s18_vdp_alloc(slow) && s18_sound_alloc(fast, slow) && s18_guard_alloc(slow);
}

int s18_start(s18_set_id_t set, int variant, const uint8_t *const *parts, const uint32_t *part_sizes,
              s18_alloc_fn fast, s18_alloc_fn slow)
{
    if ((int)set < 0 || set >= S18_SET_COUNT || variant < 0 || variant >= s18_sets[set].nvariants)
        return 0;
    m.set = -1;
    m.fast_bytes = 0;
    for (int p = 0; p < S18_P_COUNT; p++)
    {
        m.part[p] = parts[p];
        m.part_size[p] = part_sizes[p];
    }
    m.romboard = s18_sets[set].variant_board[variant];
    m.controls = s18_sets[set].controls;
    m.coin1 = s18_sets[set].variant_coin1[variant] ? s18_sets[set].variant_coin1[variant] : 0x01;
    m.has_mcu = s18_sets[set].variant_mcu[variant] == 1 && parts[S18_P_MCU];

    /* the hottest pages of the program ROM, copied into SRAM */
    for (int i = 0; i < 128; i++)
        hot_copy[i] = NULL;
    for (int i = 0; i < nhot[set]; i++)
    {
        const uint32_t ro = (uint32_t)hot_pages[set][i] << 12;
        if (ro + 4096 > part_sizes[S18_P_MAIN])
            continue;
        uint16_t *copy = fast ? (uint16_t *)fast(4096) : NULL;
        if (!copy)
            break;
        memcpy(copy, parts[S18_P_MAIN] + ro, 4096);
        hot_copy[ro >> 12] = copy;
        m.fast_bytes += 4096;
    }

    /* the memory s18_alloc keeps, all from slow when it was not called */
    if (!s18_alloc(NULL, slow))
        return 0;

    uint8_t dips[S18_DIP_PORTS];
    s18_dip_defaults(set, variant, dips);
    s18_set_dips(dips);
    m.set = set;
    m.variant = variant;

    static int cpu_done;
    if (!cpu_done)
    {
        m68k_init();
        m68k_set_cpu_type(M68K_CPU_TYPE_68000);
        cpu_done = 1;
    }
    s18_mcu_start(m.has_mcu ? parts[S18_P_MCU] : NULL, part_sizes[S18_P_MCU]);
    s18_video_scan_tiles();
    s18_sound_start(fast);
    s18_reset();
    return 1;
}

int s18_running(void)
{
    return m.set;
}

uint32_t s18_fast_bytes(void)
{
    return m.fast_bytes;
}

const s18_stats_t *s18_stats(void)
{
    m.stats.main_pc = m68k_get_reg(NULL, M68K_REG_PC);
    m.stats.mcu_pc = s18_mcu_pc();
    extern uint32_t s18_m68k_spins;
    m.stats.m68k_spins = s18_m68k_spins;
    return &m.stats;
}

void s18_set_dips(const uint8_t *ports)
{
    for (int p = 0; p < S18_DIP_PORTS; p++)
        m.dsw[p] = ports[p];
}

void s18_reset(void)
{
    if (m.set < 0)
        return;
    memset(m.workram, 0, sizeof(m.workram));
    memset(m.tileram, 0, sizeof(m.tileram));
    memset(m.textram, 0, sizeof(m.textram));
    memset(m.palram, 0, sizeof(m.palram));
    memset(m.sprram, 0, sizeof(m.sprram));
    memset(m.mapper, 0, sizeof(m.mapper));
    m.to_sound = 0;
    m.from_sound = 0;
    m.vdp_enable = 0;
    m.vdp_mixing = 0;
    s18_video_reset_banks();
    s18_controls_reset();
    s18_guard_reset();
    io5296_reset();
    s18_vdp_reset();
    memset(m.latched_page, 0, sizeof(m.latched_page));
    memset(m.latched_xscroll, 0, sizeof(m.latched_xscroll));
    memset(m.latched_yscroll, 0, sizeof(m.latched_yscroll));
    m.palette_dirty = 1;
    m.nevents = 0;
    m.frame = 0;
    for (int i = 0; i < S18_REPLY_SLOTS; i++)
    {
        m.replies[i].frame = UINT32_MAX;
        m.replies[i].n = 0;
    }
    done = debt = 0;
    in_reset = 0;
    stall = 0;
    irq_lines = 0;
    memset(&m.stats, 0, sizeof(m.stats));
    update_mapping();
    s18_video_reset();
    s18_mcu_reset();
    m68k_set_irq(0);
    m68k_pulse_reset();
}

/* ---------------------------------------------------------------------------
 * Running
 * ------------------------------------------------------------------------ */

/* The 68000 up to cycle `target` of the frame: held in reset or stalled, its
 * cycles pass without it. */
static void S18_HOT(run_main_to)(int32_t target)
{
    while (done < target)
    {
        int32_t n = target - done;
        if (in_reset)
        {
            done = target;
            break;
        }
        if (stall > 0)
        {
            const int32_t s = stall < n ? stall : n;
            stall -= s;
            done += s;
            continue;
        }
        S18_PROF_START(t0);
        done += m68k_execute(n);
        S18_PROF_ADD(11, t0);
    }
}

/* The 68000 and the 8751 in turn up to cycle `target` of the frame. */
static void S18_HOT(run_to)(int32_t target)
{
    if (!m.has_mcu)
    {
        run_main_to(target);
        return;
    }
    while (done < target)
    {
        int32_t next = done + S18_MCU_SLICE;
        if (next > target)
            next = target;
        run_main_to(next);
        s18_mcu_run_to((uint32_t)done);
    }
}

/* The sound board's replies due in this frame (those of the frame
 * S18_REPLY_DELAY before), or NULL; the next one to give. */
static const s18_replies_t *replies;
static uint32_t next_reply;

/* run_to, giving the replies due before `target` at their cycles: MAME's
 * write_from_sound, the byte and the 8751's INT1. */
static void S18_HOT(run_replies_to)(int32_t target)
{
    while (replies && next_reply < replies->n && (int32_t)replies->cycle[next_reply] < target)
    {
        run_to((int32_t)replies->cycle[next_reply]);
        m.from_sound = replies->value[next_reply++];
        s18_mcu_set_int(1);
        m.stats.sound_replies++;
    }
    run_to(target);
}

void S18_HOT(s18_run_frame)(uint32_t inputs)
{
    if (m.set < 0)
        return;
    m.inputs = inputs;
    s18_controls_frame(inputs);
    m.nevents = 0;
    S18_PROF_START(t0);

    /* the replies of the sound board's frame S18_REPLY_DELAY before */
    replies = NULL;
    next_reply = 0;
    if (m.frame >= S18_REPLY_DELAY)
    {
        const uint32_t k = m.frame - S18_REPLY_DELAY;
        const s18_replies_t *r = &m.replies[k % S18_REPLY_SLOTS];
        if (r->frame == k && r->n)
            replies = r;
    }

    /* the start of vblank: IRQ4 to the 68000, or INT0 to the 8751 */
    s18_mcu_frame_start();
    if (m.has_mcu)
        s18_mcu_set_vblank(1);
    else
    {
        irq_lines |= 1 << 4;
        update_irq();
        m.stats.main_irqs++;
    }

    done = debt;
    run_replies_to((int32_t)S18_LINE_CYCLES(S18_LATCH_LINE));
    /* line 261: the tilemaps latch their registers; line 0: the end of
     * vblank, one line later */
    s18_video_latch();
    run_replies_to((int32_t)S18_LINE_CYCLES(S18_LATCH_LINE + 1));
    if (m.has_mcu)
        s18_mcu_set_vblank(0);
    run_replies_to(S18_MAIN_PER_FRAME);
    s18_mcu_run_to(S18_MAIN_PER_FRAME);
    debt = done - S18_MAIN_PER_FRAME;
    m.frame++;
    S18_PROF_ADD(0, t0);
    if (m.nevents > (int)m.stats.max_events)
        m.stats.max_events = (uint32_t)m.nevents;
}

int s18_take_events(const s18_event_t **events, uint32_t *frame)
{
    *events = m.events;
    *frame = m.frame - 1;
    return m.nevents;
}
