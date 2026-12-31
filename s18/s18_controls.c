/*
 * The controls that are not joysticks, moved with a controller's d-pad, after
 * MAME's sega/segas18.cpp (its custom I/O handlers and the correction of
 * Laser Ghost's guns), machine/msm6253.cpp and machine/upd4701.cpp (license
 * BSD-3-Clause, copyright-holders Aaron Giles, AJR and smf).
 *
 * Laser Ghost's guns sit on stands and report where they point through an
 * MSM6253, a converter of 8 bits that the game reads a bit at a time, the
 * highest first. Here the d-pad moves a sight over the picture, faster the
 * longer it is held; the cabinet shows none, so one is drawn while the
 * player does something. The left gun stands beside the screen, which the
 * game corrects for: MAME's formulas undo that, so that a shot lands at the
 * sight.
 *
 * Wally's trackballs count into uPD4701s (12 bits an axis), which the game
 * reads a byte at a time and resets.
 */
#include <string.h>

#include "s18_internal.h"

#define SIGHT_FRAMES 300 /* the sight goes 5 seconds after the player's last input */

typedef struct
{
    int32_t x, y;      /* a gun: where it points, in 1/16 pixel; a ball: its counters */
    int16_t held;      /* frames the d-pad is held */
    int16_t seen;      /* frames the sight still shows */
    uint16_t x0, y0;   /* a ball: the counters at the last reset */
} control_t;

static control_t ctl[2];
static uint8_t adc;        /* the converter's shift register */
static uint8_t gun_select; /* the converter's channels 2 and 3: the right gun, not the middle one */

/* The cabinet's battery keeps what its guns read at two points near the
 * picture's corners, which the operator shows it once; without that the game
 * stops at its adjustment screen. This is the same for these guns: the lowest
 * and the highest X and Y of the left, the middle and the right one, with the
 * game's second copy and its checksum. */
static void guns_adjusted(void)
{
    static const uint8_t adjusted[4] = {6, 246, 249, 9}; /* at 8,8 and 311,215 */
    for (int copy = 0; copy < 2; copy++)
        for (int i = 0; i < 6; i++)
            m.workram[(0x3c + 0x60 * copy) / 2 + i] =
                (uint16_t)((adjusted[2 * i & 3] << 8) | adjusted[(2 * i & 3) + 1]);
    uint16_t sum = 0;
    for (int i = 0; i < 48; i++)
    {
        sum ^= m.workram[i];
        sum = (uint16_t)((sum & 1) ? (sum >> 1) ^ 0x8810 : sum >> 1);
    }
    m.workram[0xde / 2] = sum;
}

void s18_controls_reset(void)
{
    memset(ctl, 0, sizeof(ctl));
    if (s18_sets[m.set].controls == S18_CTL_GUN)
    {
        for (int p = 0; p < 2; p++)
        {
            ctl[p].x = (p ? 200 : 120) * 16;
            ctl[p].y = S18_H / 2 * 16;
        }
        guns_adjusted();
    }
    adc = 0;
    gun_select = 0;
}

void s18_controls_frame(uint32_t inputs)
{
    const int kind = s18_sets[m.set].controls;
    if (kind == S18_CTL_JOYSTICK)
        return;
    for (int p = 0; p < 2; p++)
    {
        control_t *c = &ctl[p];
        const uint32_t in = (inputs >> (8 * p)) & 0x7f;
        const int dx = ((in & S18_IN_RIGHT) ? 1 : 0) - ((in & S18_IN_LEFT) ? 1 : 0);
        const int dy = ((in & S18_IN_DOWN) ? 1 : 0) - ((in & S18_IN_UP) ? 1 : 0);
        if (in)
            c->seen = SIGHT_FRAMES;
        else if (c->seen)
            c->seen--;
        if (!dx && !dy)
        {
            c->held = 0;
            continue;
        }
        if (c->held < 40)
            c->held++;
        if (kind == S18_CTL_GUN)
        {
            /* 1 pixel a frame at first, 6 after 2/3 second */
            const int step = 16 + 2 * c->held;
            c->x += dx * step;
            c->y += dy * step;
            c->x = c->x < 0 ? 0 : c->x > (S18_W - 1) * 16 ? (S18_W - 1) * 16 : c->x;
            c->y = c->y < 0 ? 0 : c->y > (S18_H - 1) * 16 ? (S18_H - 1) * 16 : c->y;
        }
        else
        {
            const int step = 2 + c->held / 4;
            c->x -= dx * step; /* MAME: PORT_REVERSE */
            c->y += dy * step;
        }
    }
}

/* MAME's lghost_x1_r and lghost_y1_r with the gun at x, y (0 to 255, y from
 * the bottom), in 1/100 */
static uint8_t line(int v, int slope, int base)
{
    return (uint8_t)((v * slope + base + 50) / 100);
}

static uint8_t left_gun_x(int x)
{
    if (x >= 26 && x <= 85)
        return line(x, 113, 95);
    if (x >= 86 && x <= 140)
        return line(x, 110, 400);
    if (x >= 141 && x <= 190)
        return line(x, 102, 1120);
    if (x >= 191 && x <= 240)
        return line(x, 76, 6260);
    return (uint8_t)x;
}

static uint8_t left_gun_y(int x, int y)
{
    if (x >= 50 && x <= 99 && y >= 130 && y <= 225)
        return line(y, 94, 80);
    if (x >= 100 && x <= 199 && y >= 100 && y <= 225)
        return line(y, 89, 600);
    if (x >= 200 && x <= 249)
    {
        if (y >= 30 && y <= 55)
            return line(y, 78, 1828);
        if (y >= 100 && y <= 205)
            return line(y, 70, 2800);
        if (y >= 206 && y <= 225)
            return line(y, 158, -15148);
    }
    return (uint8_t)y;
}

/* the converter's channels: the left gun's Y and X, the middle (or right)
 * gun's Y and X */
static uint8_t gun_channel(unsigned ch)
{
    const control_t *c = &ctl[ch >> 1];
    if (ch >= 2 && gun_select)
        return 0x80; /* the right gun: player 3, not played */
    const int x = (c->x * 255 / (S18_W - 1) + 8) / 16;
    const int y = 255 - (c->y * 255 / (S18_H - 1) + 8) / 16;
    if (ch >= 2)
        return (uint8_t)((ch & 1) ? x : y);
    return (ch & 1) ? left_gun_x(x) : left_gun_y(x, y);
}

int s18_controls_read(unsigned offset, unsigned *v)
{
    const int kind = s18_sets[m.set].controls;
    offset &= 0x1fff;
    if (kind == S18_CTL_GUN && offset >= 0x1808 && offset < 0x180c)
    {
        *v = (adc & 0x80) | 0x7f;
        adc = (uint8_t)(adc << 1);
        return 1;
    }
    if (kind == S18_CTL_BALL && offset >= 0x1800 && offset < 0x180c)
    {
        const unsigned chip = (offset >> 2) & 3;
        unsigned count = 0;
        if (chip < 2)
            count = ((offset & 2) ? (unsigned)ctl[chip].y - ctl[chip].y0 : (unsigned)ctl[chip].x - ctl[chip].x0) & 0xfff;
        *v = (offset & 1) ? count >> 8 : count & 0xff;
        return 1;
    }
    return 0;
}

void s18_controls_write(unsigned offset, unsigned v)
{
    const int kind = s18_sets[m.set].controls;
    offset &= 0x1fff;
    if (kind == S18_CTL_GUN)
    {
        if (offset >= 0x1808 && offset < 0x180c)
            adc = gun_channel(offset & 3);
        else if (offset == 0x1810)
            gun_select = v & 1;
    }
    else if (kind == S18_CTL_BALL && offset >= 0x1800 && offset < 0x1808)
    {
        control_t *c = &ctl[(offset >> 2) & 3];
        c->x0 = (uint16_t)c->x;
        c->y0 = (uint16_t)c->y;
    }
}

/* The sights over a finished row: a cross with an open centre, in the
 * players' colours, with a dark edge. */
void S18_HOT(s18_controls_row)(uint16_t *d, int y)
{
    static const uint16_t colour[2] = {0x03ff, 0x7fe0}; /* as the game marks them: blue, yellow */
    if (s18_sets[m.set].controls != S18_CTL_GUN)
        return;
    for (int p = 1; p >= 0; p--)
    {
        const control_t *c = &ctl[p];
        const int cx = (c->x + 8) >> 4, dy = y - ((c->y + 8) >> 4);
        if (!c->seen || dy < -8 || dy > 8)
            continue;
        const int ady = dy < 0 ? -dy : dy;
        for (int dx = -8; dx <= 8; dx++)
        {
            const int x = cx + dx, adx = dx < 0 ? -dx : dx;
            if ((unsigned)x >= S18_W)
                continue;
            const int arm = (dy == 0 && adx >= 3 && adx <= 7) || (dx == 0 && ady >= 3 && ady <= 7);
            const int edge = (ady <= 1 && adx >= 2) || (adx <= 1 && ady >= 2);
            if (arm || (!dx && !dy))
                d[x] = colour[p];
            else if (edge)
                d[x] = 0;
        }
    }
}
