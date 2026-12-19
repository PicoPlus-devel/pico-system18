/*
 * The way of a band of the picture to the canvas, when it is not drawn there
 * at once: turned, for a vertical game, and through the flashing guard.
 *
 * The flashing guard calms a game's flashing effects. Many System 18 games
 * flash the picture or a large part of it, some at every other frame. That
 * can harm people with photosensitive epilepsy, so it is not shown as it is
 * unless the player turns it on (S18_OPT_FLASHING).
 *
 * It finds a flash in the finished picture, in cells of 16x8 pixels: their
 * average red, green and blue go away and come back, and most of the cells
 * that change in an area do it the same way at once. What scrolls or moves
 * changes cells too, but each in its own way.
 *
 * Then it looks for the cause. Nearly all the large flashes are one thing
 * the game switches to and fro (s18_hold_t): colours of the palette, a
 * tilemap's page, a scroll value that moves a plane of the VDP in and out,
 * a text layer filled with one tile. If such a thing changed at the flash's
 * frames, the drawing is given one of its two values until the game stops
 * switching it: the picture stays sharp, and only the flash is gone. The
 * game itself is not touched.
 *
 * What flashes without such a cause (sprites that blink) is softened in the
 * finished picture: the area follows the game's slowly.
 */
#include <stdlib.h>
#include <string.h>

#include "s18_internal.h"
#include "s18_vdp.h"

#define CELL_W 16
#define CELL_H S18_BAND /* 8 */
#define COLS (S18_W / CELL_W)
#define BANDS (S18_H / CELL_H)
#define CELLS (COLS * BANDS)
#define AREA_COLS 5 /* the picture in 4 by 4 areas of 5 by 7 cells */
#define AREA_BANDS 7
#define AREAS ((COLS / AREA_COLS) * (BANDS / AREA_BANDS))

/* a flash in the cells */
#define CHANGE 32      /* in a cell's average, 0 to 248: 4 of the 31 levels */
#define CELL_WINDOW 20 /* frames: a change back this soon belongs to a flash */
#define AREA_MIN 3     /* an area's cells that came back the same way, and */
#define AREA_PART(n) ((n) * 3 / 5) /* of all its cells that changed */
#define EVENT_AREA (CELLS * 3 / 100) /* the cells of all such areas */
#define WINDOW 60      /* frames: a second (the W3C's limit is three flashes, six changes) */
#define TRIGGER 2      /* such changes in it, of cells that came back before */
#define CELL_HOT 20    /* frames a cell is softened after one */
#define SOFT_SHIFT 3   /* by 1/8 of the difference a frame */

/* a cause */
#define USUAL_STEP 4   /* how fast a cell's usual colours follow, a frame */
#define HOLD_WINDOW 12 /* frames between its changes; slower is no flash */
#define HOLD_CHAIN 2   /* its changes to and fro before it is held */
#define HOLD_LATE 8    /* frames past its rhythm that let it go */
#define HOLD_AGAIN 180 /* frames after which it is no longer known for it */

typedef struct
{
    uint8_t level[3]; /* the last picture's red, green and blue */
    uint8_t changed;  /* it changed in the last picture */
    uint8_t usual[3]; /* its colours in the long run */
    uint8_t hot;      /* pictures it is still softened */
} cell_t; /* 8 bytes, a line of the PSRAM's cache: read and written for every picture */

/* The last change of a cell's colours: only used when there is another one. */
typedef struct
{
    uint16_t at[3];   /* the picture (g.pictures) */
    int8_t dir[3];    /* 0: none yet, 1 up, -1 down */
    uint8_t from[3];  /* where it started */
    uint8_t chain[3]; /* changes back in a row (to 2) */
} change_t;

typedef struct
{
    uint16_t value[2]; /* the two values it goes between */
    uint16_t at;       /* the frame of the last change */
    uint8_t len[2];    /* how long it had each the last time */
    uint8_t now;       /* which one it has */
    uint8_t chain;     /* changes between the two in a row */
    uint8_t held;      /* 0, or which one is shown + 1 */
    uint8_t known;     /* the last held, for when it flashes again */
} item_t;

static cell_t *cells;                /* BANDS rows of COLS */
static change_t *changes;            /* the same */
static item_t *items;                /* S18_HOLDS */
static uint16_t *text_copy;          /* the text layer before it was filled */
static uint32_t S18_RAM_DATA held_bits[(S18_HOLDS + 31) / 32];

static struct
{
    int32_t frame;    /* the one being made */
    uint16_t pictures; /* drawn, up to this one */
    uint32_t events;  /* bit n: the frame before n others had a flash's change */
    uint16_t far[32]; /* how far these frames' pictures were from the usual one, a ring */
    uint32_t dist;    /* the same of this picture, so far */
    struct
    {
        int32_t event[TRIGGER]; /* the frames of the last flashes' changes, a ring */
        int next, last_sign;
        int8_t net[AREAS];      /* this picture's: cells back up less cells back down, */
        int8_t again[AREAS];    /* of them those that came back before, */
        uint8_t changed[AREAS]; /* and all that changed */
    } ch[3];
    uint8_t flash[AREAS]; /* the last picture flashed here */
    uint8_t on, fresh;   /* fresh: nothing known of the frames before */
    uint8_t drawn, drawn_before; /* this frame's picture, the last one's */
    uint8_t active;      /* softening */
    uint8_t settling;    /* something is held since this frame: its last change */
} g;

int s18_guard_alloc(s18_alloc_fn slow)
{
    if (!cells)
        cells = (cell_t *)slow(CELLS * sizeof(cell_t));
    if (!changes)
        changes = (change_t *)slow(CELLS * sizeof(change_t));
    if (!items)
        items = (item_t *)slow(S18_HOLDS * sizeof(item_t));
    if (!text_copy)
        text_copy = (uint16_t *)slow(S18_TEXT_WORDS * sizeof(uint16_t));
    return cells && changes && items && text_copy;
}

void s18_guard_reset(void)
{
    const uint8_t on = g.on;
    memset(&g, 0, sizeof(g));
    g.on = on;
    g.fresh = 1;
    for (int c = 0; c < 3; c++)
        for (int i = 0; i < TRIGGER; i++)
            g.ch[c].event[i] = -WINDOW;
    memset(held_bits, 0, sizeof(held_bits));
    if (cells)
        memset(cells, 0, CELLS * sizeof(cell_t));
    if (changes)
        memset(changes, 0, CELLS * sizeof(change_t));
    if (items)
        memset(items, 0, S18_HOLDS * sizeof(item_t));
    /* the colours anew, without held ones */
    m.palette_dirty = 1;
    s18_vdp_cram_dirty = 1;
}

int s18_guard_on(void)
{
    return m.set >= 0 && cells && s18_sets[m.set].flashing && !(m.dsw[S18_DIP_OPTS] & S18_OPT_FLASHING);
}

/* Whether the picture just drawn had a flash's change: in one of the colours
 * the cells of all areas where most of what changed came back the same way.
 * And whether to soften: cells that came back again did it TRIGGER times in a
 * second. */
static int look_at_picture(void)
{
    int event = 0, active = 0;
    for (int c = 0; c < 3; c++)
    {
        int net = 0, net_again = 0;
        for (int a = 0; a < AREAS; a++)
        {
            const int part = AREA_PART(g.ch[c].changed[a]), n = g.ch[c].net[a], n2 = g.ch[c].again[a];
            if (abs(n) >= AREA_MIN && abs(n) >= part)
                net += n;
            if (abs(n2) >= AREA_MIN && abs(n2) >= part)
            {
                net_again += n2;
                g.flash[a] = 1;
            }
        }
        if (abs(net) >= EVENT_AREA)
            event = 1;
        const int sign = net_again < 0 ? -1 : 1;
        if (abs(net_again) >= EVENT_AREA && sign != g.ch[c].last_sign)
        {
            g.ch[c].event[g.ch[c].next] = g.frame;
            g.ch[c].next = (g.ch[c].next + 1) % TRIGGER;
            g.ch[c].last_sign = sign;
        }
        /* event[next] is the oldest of the last TRIGGER */
        if (g.frame - g.ch[c].event[g.ch[c].next] < WINDOW)
            active = 1;
    }
    if (g.settling)
        memset(g.flash, 0, sizeof(g.flash));
    g.settling = 0;
    g.active = (uint8_t)active;
    return event;
}

void s18_guard_begin(void)
{
    const uint8_t on = (uint8_t)s18_guard_on();
    if (on != g.on)
    {
        g.on = on;
        s18_guard_reset();
    }
    if (!on)
        return;
    memset(g.flash, 0, sizeof(g.flash));
    const int event = g.drawn && !g.fresh && look_at_picture();
    g.events = (g.events << 1) | (uint32_t)event;
    if (event && !g.drawn_before) /* it may have come with the frame not drawn */
        g.events |= 2;
    g.far[g.frame & 31] = g.drawn ? (uint16_t)(g.dist >> 4) : g.far[(g.frame - 1) & 31];
    g.dist = 0;
    for (int c = 0; c < 3; c++)
    {
        memset(g.ch[c].net, 0, sizeof(g.ch[c].net));
        memset(g.ch[c].again, 0, sizeof(g.ch[c].again));
        memset(g.ch[c].changed, 0, sizeof(g.ch[c].changed));
    }
    if (g.drawn)
    {
        g.fresh = 0;
        g.pictures++;
    }
    g.drawn_before = g.drawn;
    g.drawn = 0;
    g.frame++;
}

/* The colours are looked at when they change; a held one at every frame, to
 * let it go in time. */
int s18_guard_holds(int first, int count)
{
    if (g.on)
        for (int i = first / 32; i <= (first + count - 1) / 32; i++)
            if (held_bits[i])
                return 1;
    return 0;
}

int S18_HOT(s18_guard_held)(int item)
{
    return (held_bits[item >> 5] >> (item & 31)) & 1;
}

int s18_guard_fresh(void)
{
    return g.on && g.fresh;
}

static void hold(int item, item_t *it, int which) /* which: 0 none, or the value + 1 */
{
    it->held = (uint8_t)which;
    if (!which)
    {
        held_bits[item >> 5] &= ~(1u << (item & 31));
        return;
    }
    it->known = (uint8_t)which;
    held_bits[item >> 5] |= 1u << (item & 31);
    /* the cause is found: no softening for it */
    g.settling = 1;
    memset(g.flash, 0, sizeof(g.flash));
}

uint16_t s18_guard_hold(int item, uint16_t v)
{
    if (!g.on)
        return v;
    item_t *it = &items[item];
    const unsigned age = (uint16_t)((uint16_t)g.frame - it->at);
    if (v == it->value[it->now])
    {
        int rhythm = it->len[0] > it->len[1] ? it->len[0] : it->len[1];
        if (rhythm > HOLD_WINDOW)
            rhythm = HOLD_WINDOW;
        if (it->held && age > (unsigned)(rhythm + HOLD_LATE))
            hold(item, it, 0); /* the game has stopped */
        return it->held ? it->value[it->held - 1] : v;
    }
    const uint8_t len = (uint8_t)(age > 255 ? 255 : age);
    it->len[it->now] = len;
    if (v == it->value[!it->now] && len <= HOLD_AGAIN)
    {
        it->now = !it->now;
        it->chain = len > HOLD_WINDOW ? 0 : it->chain < 255 ? it->chain + 1 : 255;
        if (it->known)
        {
            if (!it->held)
                hold(item, it, it->known);
        }
        /* was its last change a flash's? */
        else if (it->chain >= HOLD_CHAIN && ((g.events >> (age - 1)) & 1))
        {
            /* the value with the more usual picture: the last frame's, which
             * had the other one, or that before its last change; of the text
             * layer not the fill */
            const int other = g.far[(g.frame - 1) & 31] < g.far[(g.frame - 1 - (int)age) & 31];
            const int which = item == S18_HOLD_TEXT ? it->value[0] != 0 : other ? !it->now : it->now;
            if (item != S18_HOLD_TEXT || !it->value[which])
                hold(item, it, which + 1);
        }
    }
    else
    {
        if (it->held)
            hold(item, it, 0);
        it->value[0] = it->value[it->now];
        it->len[0] = len;
        it->value[1] = v;
        it->now = 1;
        it->chain = it->known = 0;
    }
    it->at = (uint16_t)g.frame;
    return it->held ? it->value[it->held - 1] : v;
}

const uint16_t *s18_guard_text(const uint16_t *cells_now, uint16_t fill)
{
    if (!g.on)
        return cells_now;
    const uint16_t shown = s18_guard_hold(S18_HOLD_TEXT, fill);
    const item_t *it = &items[S18_HOLD_TEXT];
    if (fill)
        return shown ? cells_now : text_copy;
    if (it->held || (it->chain && (uint16_t)((uint16_t)g.frame - it->at) <= HOLD_WINDOW))
        memcpy(text_copy, cells_now, S18_TEXT_WORDS * sizeof(uint16_t));
    return cells_now;
}

/* A cell's pixels on the canvas, where the next pixel of a row is dx further
 * and the next row dy: the game's. */
static inline void copy_cell(uint16_t *d, int dx, int dy, const uint16_t *s)
{
    for (int y = 0; y < CELL_H; y++, d += dy, s += S18_W)
    {
        if (dx == 1)
        {
            /* by words: memcpy() lives in flash */
            for (int x = 0; x < CELL_W / 2; x++)
                ((uint32_t *)d)[x] = ((const uint32_t *)s)[x];
            continue;
        }
        uint16_t *p = d;
        for (int x = 0; x < CELL_W; x++, p += dx)
            *p = s[x];
    }
}

/* The same, only a part nearer to the game's than what is there. Rounded down
 * and up in turn, so that they arrive there. */
static void S18_HOT(soften_cell)(uint16_t *d, int dx, int dy, const uint16_t *s, int up)
{
    const uint32_t fields = 0x03e07c1fu; /* green, red, blue, with room between */
    const uint32_t keep = (1u << SOFT_SHIFT) - 1;
    const uint32_t round = up ? keep * 0x00200401u : 0;
    for (int y = 0; y < CELL_H; y++, d += dy, s += S18_W)
    {
        uint16_t *p = d;
        if (dx == 1)
        {
            /* two pixels at once: the same, of both words' halves in turn */
            const uint32_t odd = 0x03e0f81fu, round0 = up ? keep * 0x00200401u : 0, round1 = up ? keep * 0x00200801u : 0;
            for (int x = 0; x < CELL_W / 2; x++)
            {
                const uint32_t a = ((uint32_t *)d)[x], b = ((const uint32_t *)s)[x];
                const uint32_t v0 = (((a & fields) * keep + (b & fields) + round0) >> SOFT_SHIFT) & fields;
                const uint32_t v1 = ((((a >> 5) & odd) * keep + ((b >> 5) & odd) + round1) >> SOFT_SHIFT) & odd;
                ((uint32_t *)d)[x] = v0 | (v1 << 5);
            }
            continue;
        }
        for (int x = 0; x < CELL_W; x++, p += dx)
        {
            const uint32_t a = (*p | ((uint32_t)*p << 16)) & fields;
            const uint32_t b = (s[x] | ((uint32_t)s[x] << 16)) & fields;
            const uint32_t v = ((a * keep + b + round) >> SOFT_SHIFT) & fields;
            *p = (uint16_t)(v | (v >> 16));
        }
    }
}

/* Takes a cell's colours and says whether it is to be softened. */
static inline int look_at_cell(int n, const uint16_t *px, int stride, int area)
{
    cell_t *cell = &cells[n];
    /* the average of two of its rows, 32 pixels: the whole width, as a
     * pattern that moves past must not change it. Two pixels at once, their
     * components in two words with room between to add 16. */
    uint32_t s0 = 0, s1 = 0; /* green, red, blue; red, blue, green */
    for (int y = 1; y < CELL_H; y += 4)
    {
        const uint32_t *w = (const uint32_t *)(px + y * stride);
#define S18_ADD(k) s0 += w[k] & 0x03e07c1fu, s1 += (w[k] >> 5) & 0x03e0f81fu
        S18_ADD(0); S18_ADD(1); S18_ADD(2); S18_ADD(3);
        S18_ADD(4); S18_ADD(5); S18_ADD(6); S18_ADD(7);
#undef S18_ADD
    }
    const uint32_t sum[3] = {((s0 >> 10) & 0x7ff) + (s1 >> 21), (s0 >> 21) + (s1 & 0x7ff),
                             (s0 & 0x3ff) + ((s1 >> 11) & 0x3ff)};
    if (cell->changed && g.flash[area])
        cell->hot = CELL_HOT;
    else if (cell->hot)
        cell->hot--;
    cell->changed = 0;
    for (int k = 0; k < 3; k++)
    {
        const int v = (int)(sum[k] >> 2), old = cell->level[k], d = v - old;
        cell->level[k] = (uint8_t)v;
        const int far = v - cell->usual[k];
        g.dist += (uint32_t)abs(far);
        cell->usual[k] = (uint8_t)(cell->usual[k] + (far > USUAL_STEP ? USUAL_STEP : far < -USUAL_STEP ? -USUAL_STEP : far));
        if (abs(d) < CHANGE)
            continue;
        change_t *last = &changes[n];
        const int sign = d < 0 ? -1 : 1, dir = last->dir[k];
        g.ch[k].changed[area]++;
        cell->changed = 1;
        if (dir != sign) /* not the same way as the last change */
        {
            const int age = (uint16_t)(g.pictures - last->at[k]);
            const int was = old - last->from[k]; /* that change */
            if (dir && age <= CELL_WINDOW && abs(v - last->from[k]) * 3 <= abs(was)) /* and back */
            {
                g.ch[k].net[area] = (int8_t)(g.ch[k].net[area] + sign);
                if (last->chain[k] < 2)
                    last->chain[k]++;
                if (last->chain[k] == 2)
                    g.ch[k].again[area] = (int8_t)(g.ch[k].again[area] + sign);
            }
            else
                last->chain[k] = 0;
            last->from[k] = (uint8_t)old;
        }
        last->dir[k] = (int8_t)sign;
        last->at[k] = g.pictures;
    }
    return g.active && cell->hot;
}

static inline int area_of(int y) /* the first of a band */
{
    return y / CELL_H / AREA_BANDS * (COLS / AREA_COLS);
}

int s18_guard_soft(void)
{
    return g.active;
}

void S18_HOT(s18_guard_look)(const uint16_t *px, int stride, int y)
{
    const int first = y / CELL_H * COLS, areas = area_of(y);
    g.drawn = 1;
    for (int c = 0; c < COLS; c++, px += CELL_W)
        look_at_cell(first + c, px, stride, areas + c / AREA_COLS);
}

void S18_HOT(s18_show_band)(uint16_t *fb, int stride, s18_view_t view, const uint16_t *px, int y, int guard)
{
    int dx = 1, dy = stride;
    if (view == S18_VIEW_TURNED)
    {
        dx = -1;
        dy = -stride;
        fb += (S18_H - 1) * stride + S18_W - 1;
    }
    else if (view == S18_VIEW_UPRIGHT)
    {
        if (s18_sets[m.set].rot == S18_ROT270) /* a quarter counter-clockwise */
        {
            dx = -stride;
            dy = 1;
            fb += (S18_W - 1) * stride;
        }
        else /* a quarter clockwise */
        {
            dx = stride;
            dy = -1;
            fb += S18_H - 1;
        }
    }
    fb += y * dy;
    if (!guard)
    {
        for (int c = 0; c < COLS; c++, fb += CELL_W * dx, px += CELL_W)
            copy_cell(fb, dx, dy, px);
        return;
    }
    g.drawn = 1;
    const int first = y / CELL_H * COLS;
    const int areas = area_of(y);
    for (int c = 0; c < COLS; c++, fb += CELL_W * dx, px += CELL_W)
        if (look_at_cell(first + c, px, S18_W, areas + c / AREA_COLS))
            soften_cell(fb, dx, dy, px, (int)(g.frame & 1));
        else
            copy_cell(fb, dx, dy, px);
}
