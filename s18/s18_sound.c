/*
 * Sega System 18: the sound board, after MAME's sega/segas18.cpp (license
 * BSD-3-Clause, copyright-holders Aaron Giles): a Z80 at 8 MHz, two YM3438s
 * at 8 MHz (ym3438.c) and an RF5C68 at 10 MHz (rf5c68.c).
 *
 * Sound CPU:
 *   0000-9fff  ROM (the sound region from 0)
 *   a000-bfff  an 8 KB bank of the sound region (port a0)
 *   c000-cfff  the RF5C68's registers (0-8, mirrored every 16; write only)
 *   d000-dfff  the RF5C68's wave memory, a 4 KB window of its 64 KB
 *   e000-ffff  RAM
 *   ports (8 bits):
 *   80-83      the first YM3438 (mirrored to 8f); its IRQ is the Z80's INT
 *   90-93      the second (to 9f); its IRQ is not connected
 *   a0  (w)    the bank (mirrored to bf)
 *   c0         (r) the latch the main CPU writes, which takes its NMI back;
 *              (w) the reply, mapper register 3 (mirrored to df)
 * The latch's flag (the 315-5195's PBF) is the Z80's NMI: a write raises it,
 * the read lowers it.
 *
 * The main CPU reaches this board through the latch: the board runs a frame
 * at a time after the main CPU, from the frame's latch writes, timestamped in
 * main CPU cycles (on the board on core1, a frame behind). The board's
 * replies (port c0: Moonwalker's sound program sends the music's beat, and
 * the 8751 passes it on to the game, which waits for it) are kept with their
 * cycles and reach the main board S18_REPLY_DELAY frames later (s18.h).
 *
 * Time: the YM3438s' timers run in the board's own time, the Z80's cycles
 * (the chips' clock is the Z80's): a run of the Z80 ends where a timer
 * overflows, the overflow sets its flag and the IRQ, and the timer starts
 * again from there (MAME's external timers). The chips are rendered up to the
 * current cycle before each write that changes their sound. Their status only
 * changes at an overflow or through the Z80's own writes, so a read needs no
 * rendering, and a loop polling it can be skipped to the run's end (the
 * Z80's polling loop detector, with the status as the board's state).
 *
 * The output: 735 samples a frame (44.1 kHz at 60 frames a second) stand for
 * a frame of the machine (57.23 a second), so the chips render at 42064
 * samples a second of their own time: the whole game, its music included,
 * runs 4.8% fast, and the FM and PCM stay in tune with each other and with
 * the Z80. MAME's mix, into one speaker: each YM3438's two outputs at 0.40,
 * the RF5C68's two at 1.0.
 *
 * From pico-system16's s16_sound.c (the frame and event model).
 */
#include "s18_internal.h"

#include "rf5c68.h"
#include "ym3438.h"
#include "z80.h"

#define Z80_CLOCK 8000000
#define YM_CLOCK 8000000
#define PCM_CLOCK 10000000

/* MAME's levels in Q8: the YM3438s at 0.40, the RF5C68 at 1.0 */
#define YM_GAIN_Q8 102
#define PCM_GAIN_Q8 256

/* the whole mix, in Q8 */
#define MASTER_Q8 256

#define MAX_CHUNK 64

/* The start of the Z80's program, copied into SRAM when there is room: all
 * of Moonwalker's hot code (ROM pages 00-13 take 99% of the opcode fetches,
 * measured on the host) and its tables. PSRAM is read through the cache the
 * other core fills as well. */
#define HOT_BYTES 0x2000

#define TIMER_OFF INT32_MAX

typedef struct
{
    z80_t cpu;
    uint8_t *ram;  /* 8 KB at e000 */
    uint8_t *wave; /* the RF5C68's 64 KB */
    uint8_t latch, pbf, reply;
    s18_replies_t *replies; /* the frame's, while one is made */
    uint8_t yaddr[2]; /* the address last written to each YM3438 (the stats) */
    ym3438_t *ym[2];
    rf5c68_t pcm;
    int32_t pcm_at;  /* the last write to its registers, and to which */
    uint8_t pcm_reg;
    const uint8_t *rom; /* the sound CPU's region, packed (s18_sound_bank_map) */
    uint32_t rom_size;
    const uint8_t *hot; /* the region's first HOT_BYTES in SRAM, or NULL */
    uint16_t bank_map[S18_SOUND_BANKS]; /* a region bank's bank in rom */

    /* the time: the Z80 is at cycle base - icount of the frame */
    int32_t base;
    /* the cycle of the frame each YM timer overflows at, or TIMER_OFF */
    int32_t due[2][2];
    /* the time a timer that starts now starts from */
    int32_t timer_now;

    /* the frame being made */
    int16_t *out; /* stereo, interleaved */
    int nout, pos;
    int32_t master_q8;
} sound_t;

static sound_t snd;

/* The host harness's choice of what is heard (--only): bit 0 the YM3438s,
 * bit 1 the RF5C68. */
int s18_snd_mask = 3;

/* The host harness's level (--master), 0: the board's own. */
int s18_master_override;

/* The host harness's check (--sndref): no loop skipped on the status. */
int s18_snd_ref;

/* The host harness's log of the YM3438s' writes (--ymlog; a0 4-7: the second
 * chip) and of the RF5C68's registers (a0 8 + register), NULL on the board. */
void (*s18_ym_log)(int a0, uint8_t value, int sample);
void (*s18_upd_log)(int a0, uint8_t value, int sample);

/* ---------------------------------------------------------------------------
 * Audio
 * ------------------------------------------------------------------------ */

static inline int16_t S18_HOT(clamp16)(int32_t v)
{
    if (v > 32767)
        return 32767;
    if (v < -32768)
        return -32768;
    return (int16_t)v;
}

/* Renders the chips up to sample `upto` of the frame. */
static void S18_HOT(render_upto)(int upto)
{
    if (upto > snd.nout)
        upto = snd.nout;
    while (snd.pos < upto)
    {
        int n = upto - snd.pos;
        if (n > MAX_CHUNK)
            n = MAX_CHUNK;
        int32_t l0[MAX_CHUNK], r0[MAX_CHUNK], l1[MAX_CHUNK], r1[MAX_CHUNK], pl[MAX_CHUNK], pr[MAX_CHUNK];
        S18_PROF_START(t0);
        ym3438_render(snd.ym[0], l0, r0, n);
        ym3438_render(snd.ym[1], l1, r1, n);
        S18_PROF_ADD(2, t0);
        S18_PROF_START(t1);
        for (int i = 0; i < n; i++)
            pl[i] = pr[i] = 0;
        rf5c68_render(&snd.pcm, pl, pr, n);
        S18_PROF_ADD(3, t1);
        const int gy = (s18_snd_mask & 1) ? YM_GAIN_Q8 : 0;
        const int gp = (s18_snd_mask & 2) ? PCM_GAIN_Q8 : 0;
        int16_t *out = snd.out + 2 * snd.pos;
        S18_PROF_START(t2);
        for (int i = 0; i < n; i++)
        {
            const int32_t mix = (l0[i] + r0[i] + l1[i] + r1[i]) * gy + (pl[i] + pr[i]) * gp;
            const int16_t v = clamp16((int32_t)(((int64_t)mix * snd.master_q8) >> 16));
            out[2 * i] = v;
            out[2 * i + 1] = v;
        }
        S18_PROF_ADD(15, t2);
        snd.pos += n;
    }
}

#define LOOP_PAIR 64 /* Z80 cycles between the halves of a loop address, at most: up to 36 in Hammer Away */

static inline int32_t S18_HOT(now)(void)
{
    return snd.base - snd.cpu.icount;
}

/* The sample of the frame at Z80 cycle t. */
static inline int S18_HOT(sample_at)(int32_t t)
{
    if (t < 0)
        t = 0;
    /* 139787 * 735 fits in 32 bits: no 64-bit division (in flash) */
    return (int)(((uint32_t)t * (uint32_t)snd.nout) / S18_SOUND_PER_FRAME);
}

static inline int S18_HOT(sample_now)(void)
{
    return sample_at(now());
}

/* Ends the Z80's run at cycle t (when it is to end later). */
static void S18_HOT(stop_run)(int32_t t)
{
    const int32_t cut = snd.base - t;
    if (cut > 0)
    {
        snd.cpu.icount -= cut;
        snd.base = t;
    }
}

/* ---------------------------------------------------------------------------
 * The YM3438s' timers and IRQ
 * ------------------------------------------------------------------------ */

/* MAME's timer_handler: timer c of chip `param` overflows cnt chip clocks
 * (Z80 cycles) from now, or is stopped */
static void S18_HOT(ym_timer)(void *param, int c, int cnt, int clock)
{
    (void)clock;
    const int chip = (int)(intptr_t)param;
    if (!cnt)
    {
        snd.due[chip][c] = TIMER_OFF;
        return;
    }
    snd.due[chip][c] = snd.timer_now + cnt;
    stop_run(snd.due[chip][c]);
}

/* the first chip's IRQ is the Z80's INT */
static void S18_HOT(ym_irq)(void *param, int irq)
{
    if ((int)(intptr_t)param == 0)
        z80_set_irq_line(&snd.cpu, irq);
}

/* the earliest overflow due, its chip in *chip and timer in *c */
static inline int32_t S18_HOT(next_due)(int *chip, int *c)
{
    int32_t t = TIMER_OFF;
    for (int i = 0; i < 2; i++)
        for (int k = 0; k < 2; k++)
            if (snd.due[i][k] < t)
            {
                t = snd.due[i][k];
                *chip = i;
                *c = k;
            }
    return t;
}

/* ---------------------------------------------------------------------------
 * Sound CPU memory and ports
 * ------------------------------------------------------------------------ */

/* A page of 256 bytes of MAME's sound region, at region offset o. */
static inline const uint8_t *rom_page(uint32_t o)
{
    if (o < HOT_BYTES && snd.hot)
        return snd.hot + o;
    const uint32_t p = (uint32_t)snd.bank_map[(o >> 13) & (S18_SOUND_BANKS - 1)] * 0x2000 + (o & 0x1f00);
    return p + 256 <= snd.rom_size ? snd.rom + p : NULL;
}

static void S18_HOT(set_bank)(uint8_t data)
{
    const uint32_t ofs = (uint32_t)data * 0x2000;
    for (int p = 0; p < 0x20; p++)
        snd.cpu.rd_page[0xa0 + p] = rom_page(ofs + (uint32_t)p * 256);
}

/* the wave memory's window, after the RF5C68's write bank changed */
static void S18_HOT(map_wave)(void)
{
    for (int p = 0; p < 0x10; p++)
        snd.cpu.rd_page[0xd0 + p] = snd.wave + snd.pcm.wbank + p * 256;
}

static uint8_t S18_HOT(latch_read)(void)
{
    snd.pbf = 0;
    z80_set_nmi_line(&snd.cpu, 0);
    return snd.latch;
}

static uint8_t S18_HOT(s_read)(z80_t *cpu, uint16_t addr)
{
    (void)cpu;
    (void)addr;
    return 0xff; /* the RF5C68's registers, and the bank past the region */
}

static void S18_HOT(s_write)(z80_t *cpu, uint16_t addr, uint8_t value)
{
    (void)cpu;
    if ((addr & 0xf000) == 0xc000)
    {
        const unsigned reg = addr & 0xf;
        if (reg > 8)
            return;
        /* A loop address's two halves count as one write when the high one
         * follows the low one at once. Hammer Away starts a note on a channel
         * that runs all the time, its loop address being the note's: a sample
         * between the two writes would go by half an address, to another
         * channel's bytes, and stay there. */
        const int32_t t = now();
        const int second = reg == 5 && snd.pcm_reg == 4 && t - snd.pcm_at <= LOOP_PAIR;
        snd.pcm_reg = (uint8_t)reg;
        snd.pcm_at = t;
        if (!second)
            render_upto(sample_now());
        if (s18_upd_log)
            s18_upd_log(8 + (int)reg, value, sample_now());
        rf5c68_write(&snd.pcm, reg, value);
        if (reg == 7)
            map_wave();
        return;
    }
    if ((addr & 0xf000) == 0xd000)
    {
        /* what is still to be played of the bytes before stays as it was */
        render_upto(sample_now());
        rf5c68_mem_write(&snd.pcm, addr & 0xfff, value);
    }
}

static uint8_t S18_HOT(s_in)(z80_t *cpu, uint16_t port)
{
    (void)cpu;
    switch (port & 0xf0)
    {
    case 0x80:
    case 0x90:
        return ym3438_read(snd.ym[(port >> 4) & 1], port & 3);
    case 0xc0:
    case 0xd0:
        return latch_read();
    }
    return 0xff;
}

static void S18_HOT(s_out)(z80_t *cpu, uint16_t port, uint8_t value)
{
    (void)cpu;
    switch (port & 0xf0)
    {
    case 0x80:
    case 0x90:
    {
        const int chip = (port >> 4) & 1;
        const int t = sample_now();
        if (port & 1)
        {
            render_upto(t); /* a register: up to now with the old value */
            if ((port & 3) == 1 && snd.yaddr[chip] == 0x28 && (value & 0xf0))
                m.stats.ym_keyons++;
        }
        else
            snd.yaddr[chip] = value;
        if (s18_ym_log)
            s18_ym_log((port & 3) | (chip << 2), value, t);
        snd.timer_now = now();
        S18_PROF_START(t0);
        ym3438_write(snd.ym[chip], port & 3, value);
        S18_PROF_ADD(16, t0);
        break;
    }
    case 0xa0:
    case 0xb0:
        set_bank(value);
        break;
    case 0xc0:
    case 0xd0:
        snd.reply = value;
        if (snd.replies)
        {
            s18_replies_t *r = snd.replies;
            if (r->n < S18_MAX_REPLIES)
            {
                /* at the main CPU's cycle (5/4 of the sound CPU's); an
                 * instruction past the frame's end counts at its end */
                int32_t t = now();
                if (t < 0)
                    t = 0;
                if (t >= S18_SOUND_PER_FRAME)
                    t = S18_SOUND_PER_FRAME - 1;
                r->cycle[r->n] = ((uint32_t)t * 5u) / 4u;
                r->value[r->n++] = value;
            }
            else
                m.stats.replies_dropped++;
        }
        break;
    }
}

/* What a polling loop could see of the board but its memory: the chips'
 * status and the latch's flag. */
static uint64_t S18_HOT(spin_state)(void)
{
    return (uint64_t)ym3438_status(snd.ym[0]) | ((uint64_t)ym3438_status(snd.ym[1]) << 8) |
           ((uint64_t)snd.pbf << 16);
}

/* ---------------------------------------------------------------------------
 * Life cycle
 * ------------------------------------------------------------------------ */

/* The chips' rate in their own time: the frame's samples per machine frame. */
static int chip_rate(void)
{
    const double per_frame = (double)m.samplerate / 60.0;
    return (int)(per_frame * (double)Z80_CLOCK / (double)S18_SOUND_PER_FRAME + 0.5);
}

int s18_sound_alloc(s18_alloc_fn fast, s18_alloc_fn slow)
{
    if (!slow)
        return 0;
    /* the Z80's RAM (its stack and variables, read and written all the
     * time) in SRAM when there is room; the wave memory in PSRAM */
    if (!snd.ram && fast)
        snd.ram = (uint8_t *)fast(0x2000);
    if (!snd.ram)
        snd.ram = (uint8_t *)slow(0x2000);
    if (!snd.wave)
        snd.wave = (uint8_t *)slow(0x10000);
    if (!snd.ram || !snd.wave)
        return 0;
    return ym3438_tables((ym3438_alloc_fn)fast, (ym3438_alloc_fn)slow);
}

void s18_sound_start(s18_alloc_fn fast)
{
    snd.rom = m.part[S18_P_SOUND];
    snd.rom_size = m.part_size[S18_P_SOUND];
    s18_sound_bank_map((s18_set_id_t)m.set, m.variant, snd.bank_map);
    snd.hot = NULL;
    const uint32_t hot_at = (uint32_t)snd.bank_map[0] * 0x2000;
    if (fast && hot_at + HOT_BYTES <= snd.rom_size)
    {
        uint8_t *copy = (uint8_t *)fast(HOT_BYTES);
        if (copy)
        {
            memcpy(copy, snd.rom + hot_at, HOT_BYTES);
            snd.hot = copy;
        }
    }
    snd.master_q8 = s18_master_override                 ? s18_master_override
                    : m.set >= 0 && s18_sets[m.set].gain ? s18_sets[m.set].gain
                                                         : MASTER_Q8;
    const int rate = chip_rate();
    for (int i = 0; i < 2; i++)
        snd.ym[i] = ym3438_init(i, YM_CLOCK, rate, ym_timer, ym_irq, (void *)(intptr_t)i);
    rf5c68_init(&snd.pcm, PCM_CLOCK, (double)rate, snd.wave);
    s18_sound_reset();
}

void s18_sound_reset(void)
{
    z80_t *cpu = &snd.cpu;
    memset(snd.ram, 0, 0x2000);
    memset(snd.wave, 0, 0x10000);
    snd.latch = 0;
    snd.pbf = 0;
    snd.reply = 0;
    z80_init(cpu);
    z80_reset(cpu);
    for (int p = 0; p < 256; p++)
    {
        cpu->rd_page[p] = NULL;
        cpu->wr_page[p] = NULL;
    }
    for (int p = 0; p < 0xa0; p++)
        cpu->rd_page[p] = rom_page((uint32_t)p * 256);
    for (int p = 0; p < 0x20; p++)
        cpu->rd_page[0xe0 + p] = cpu->wr_page[0xe0 + p] = snd.ram + p * 256;
    cpu->read = s_read;
    cpu->write = s_write;
    cpu->in = s_in;
    cpu->out = s_out;
    cpu->spin_state = s18_snd_ref ? NULL : spin_state;
    snd.base = 0;
    for (int i = 0; i < 2; i++)
    {
        snd.due[i][0] = snd.due[i][1] = TIMER_OFF;
        snd.timer_now = 0;
        ym3438_reset(snd.ym[i]);
    }
    rf5c68_reset(&snd.pcm);
    map_wave();
    set_bank(0);
}

/* ---------------------------------------------------------------------------
 * A frame
 * ------------------------------------------------------------------------ */

/* Runs the sound CPU up to cycle `end` of the frame, stopping at the
 * timers' overflows. */
static void S18_HOT(run_to)(int32_t end)
{
    z80_t *cpu = &snd.cpu;
    while (now() < end)
    {
        int chip = 0, c = 0;
        int32_t stop = end;
        const int32_t due = next_due(&chip, &c);
        if (due < stop)
            stop = due;
        if (now() < stop)
        {
            if (z80_waiting(cpu))
            {
                /* halted with nothing to wake it: the time passes */
                snd.base = stop;
                cpu->icount = 0;
            }
            else
            {
                const int32_t delta = stop - snd.base;
                snd.base = stop;
#if S18_FRAME_STATS
                /* the Z80's own time: less the chips' work its writes cause */
                const uint32_t inner = s18_prof[2] + s18_prof[3] + s18_prof[15] + s18_prof[16];
                S18_PROF_START(t0);
                z80_run(cpu, delta);
                S18_PROF_ADD(14, t0);
                s18_prof[14] -= s18_prof[2] + s18_prof[3] + s18_prof[15] + s18_prof[16] - inner;
#else
                z80_run(cpu, delta);
#endif
            }
        }
        /* the overflows that are due, in their order */
        for (;;)
        {
            const int32_t t = next_due(&chip, &c);
            if (t > now())
                break;
            render_upto(sample_at(t));
            snd.timer_now = t;
            snd.due[chip][c] = TIMER_OFF; /* started again by the chip (ym_timer) */
            ym3438_timer_over(snd.ym[chip], c);
            z80_spin_break(cpu);
        }
    }
}

/* A main CPU cycle of the frame as a sound CPU cycle: 4/5. */
static inline int32_t S18_HOT(sound_cycle)(uint32_t main_cycle)
{
    return (int32_t)((main_cycle * 4u) / 5u);
}

void S18_HOT(s18_sound_frame)(uint32_t frame, const s18_event_t *events, int nevents, int16_t *audio, int n)
{
    S18_PROF_START(tz);
    for (int i = 0; i < 2 * n; i++)
        audio[i] = 0;
    S18_PROF_ADD(15, tz);
    if (m.set < 0)
        return;
    snd.out = audio;
    snd.nout = n;
    snd.pos = 0;
    s18_replies_t *replies = &m.replies[frame % S18_REPLY_SLOTS];
    replies->frame = UINT32_MAX;
    replies->n = 0;
    snd.replies = replies;

    S18_PROF_START(t0);
    for (int ev = 0; ev < nevents; ev++)
    {
        run_to(sound_cycle(events[ev].cycle));
        const s18_event_t *e = &events[ev];
        if (e->kind == S18_EV_LATCH)
        {
            snd.latch = e->value;
            snd.pbf = 1;
            z80_set_nmi_line(&snd.cpu, 1);
            m.stats.sound_irqs++;
        }
        z80_spin_break(&snd.cpu);
    }
    run_to(S18_SOUND_PER_FRAME);
    render_upto(n);
    /* the next frame's time starts here: the overshoot carried */
    snd.base -= S18_SOUND_PER_FRAME;
    snd.pcm_at -= S18_SOUND_PER_FRAME;
    if (snd.pcm_at < -LOOP_PAIR)
        snd.pcm_at = -2 * LOOP_PAIR; /* long ago */
    for (int i = 0; i < 2; i++)
        for (int k = 0; k < 2; k++)
            if (snd.due[i][k] != TIMER_OFF)
                snd.due[i][k] -= S18_SOUND_PER_FRAME;
    S18_PROF_ADD(1, t0); /* the whole board, the chips (2, 3) included */
    snd.replies = NULL;
    replies->frame = frame; /* complete (core0 reads it after core1's done) */
    m.stats.sound_pc = snd.cpu.pc.w;
    m.stats.z80_spins = snd.cpu.spins;
}
