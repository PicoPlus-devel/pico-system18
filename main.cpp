/*
 * picoSystem18 - Sega System 18 (Michael Jackson's Moonwalker, Shadow Dancer,
 * Alien Storm and seven more) for RP2350 boards with HSTX video output and
 * PSRAM.
 *
 * Boots the pico_shared framework, finds the ROM sets on the SD card, and
 * runs the board (s18/) one frame per display frame. The core has no Pico
 * dependencies and is shared with the host harness in hosttest/; this file
 * wires it to the display, audio and controller drivers and to the settings
 * menu.
 *
 * Like the other arcade games of this family there is no ROM browser:
 *   - menu() is never called; only the settings menu is used (SELECT + START, or SELECT alone
 *     outside a game).
 *   - a game is read from its folder below /roms/arcade (MWALK, SHDANCER,
 *     ...): MAME's zip, merged, or a split clone zip, as a zip or unzipped.
 *     With more than one game on the card a menu at start-up offers them;
 *     with one, it starts.
 *   - the machine's data (0.7 to 7.9 MB) is built in PSRAM at every start; a
 *     board without PSRAM shows a screen saying so. Desert Breaker's 10.7 MB
 *     do not fit: its program and sound data are kept in flash (see "The
 *     flash part").
 *
 * The picture is 320x224, in the middle of the 320x240 canvas. Hammer Away
 * and Desert Breaker are vertical: with Tate off they are turned up, on a
 * canvas of 240x320; the Tate settings show the raster for a monitor on its
 * side.
 *
 * The board runs at 384 MHz, as pico-salamander does: the 68000 and the
 * 8751, the drawing (the System 16 layers and the VDP) and the controllers
 * on core0; the sound board (the Z80, two YM3438s and the RF5C68) on core1
 * between the display's interrupts, a frame behind, from the main CPU's
 * writes to it.
 *
 * Built from pico-system16's main.cpp.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "pico/stdlib.h"
#include "pico/rand.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"

#include "ff.h"
#include "tusb.h"

#include "FrensHelpers.h"
// pico-bootLoader attract mode may start this application (bootloader builds only, see
// pico_shared/attract.h); not on a board without PSRAM, where the loader also leaves it out of
// attract mode.
FRENS_ATTRACT_DIRS_PSRAM("/roms/arcade/MWALK|/roms/arcade/SHDANCER|/roms/arcade/ASTORM|/roms/arcade/BLOXEED|"
                         "/roms/arcade/CLTCHITR|/roms/arcade/DDCREW|/roms/arcade/DESERTBR|/roms/arcade/HAMAWAY|"
                         "/roms/arcade/LGHOST|/roms/arcade/WWALLYJ");
#include "FrensFonts.h"
#include "carousel.h"
#include "carousel_art.h"
#include "arcade_ui.h"
#include "gamepad.h"
#include "menu.h"
#include "menu_settings.h"
#include "nespad.h"
#include "settings.h"
#include "vumeter.h"
#include "wiipad.h"

#include "FlashParams.h"
#include "PicoPlusPsram.h"
#include "hardware/xip_cache.h"
#include "miniz.h"

#include "s18.h"
#include "s18_input.h"

#if !HSTX
#error "picoSystem18 needs a board with HSTX video output"
#endif

// 384 MHz at 1.35 V on every board: 8 x 48 MHz, so USB runs from PLL_SYS and
// PLL_USB is the 126 MHz HSTX clock (pico_shared's setClocksAndStartStdio).
// Fixed: the Overclock entry of the settings menu is not offered.
#define S18_CLOCKFREQ_KHZ 384000
#define S18_VOLTAGE VREG_VOLTAGE_1_35

// Must be a power of two (util::RingBuffer asserts it). It holds the audio
// cushion (see pushAudio()) plus a whole frame of 735 samples. The I2S ring of
// pico_shared is given the same size in CMakeLists.txt.
#define AUDIOBUFFERSIZE 2048

// The picture is drawn in bands of DRAW_BAND rows (see presentFrame()), in
// the middle of the canvas.
#define DRAW_BAND 16

// A band that does not go straight into the framebuffer is drawn here, and
// s18_show_band() brings it there in whole pixels: a turned picture, one the
// flashing guard works on, and every one on the SPI LCD (FRENS_LCD), which
// reads the framebuffer at any moment, so that a band drawn there layer by
// layer would show half drawn. Between games, what is copied into flash goes
// through it as well.
static_assert(DRAW_BAND % S18_BAND == 0, "S18_BAND is what s18_show_band() takes");
static uint16_t __attribute__((aligned(4))) bandBuf[S18_BAND * S18_W];
#define PIC_Y ((SCREENHEIGHT - S18_H) / 2)

#define SAMPLERATE 44100
#define SAMPLES_PER_FRAME (SAMPLERATE / 60) // 735

#define ROMROOT "/roms/arcade"
#define SAVEDIR GAMESAVEDIR "/SYSTEM18" // the game chosen last and the DIP switches
#define LASTSET_FILE SAVEDIR "/LASTSET.TXT"

// The carousel never starts a game by itself (0), except in a build for timing
// on the board (CMake S18_FORCE_SET): that one after ten seconds without input.
#ifdef S18_FORCE_SET
#define CHOOSER_TIMEOUT_FRAMES (10 * 60)
#else
#define CHOOSER_TIMEOUT_FRAMES 0
#endif

// 1 (with S18_FRAME_STATS): every set on the card in turn, from Alien Storm on,
// TOUR_ATTRACT frames of attract mode and then coins and play by itself up to
// TOUR_FRAMES, over and over. For measuring all of them with one flash.
#ifndef S18_TOUR
#define S18_TOUR 0
#endif
#define TOUR_ATTRACT 3900
#define TOUR_FRAMES 6300

// 1: print the time spent per part of a frame over the serial console every
// 5 seconds. For measuring a board.
#ifndef S18_FRAME_STATS
#define S18_FRAME_STATS 0
#endif

// Output gains in Q8 (256 = unity). The board's mix peaks at about half of
// full scale; the I2S DAC drives the amplifier or headphones directly and gets
// a quarter, as in pico-galagino.
#ifndef DVI_AUDIO_GAIN_Q8
#define DVI_AUDIO_GAIN_Q8 256
#endif
#ifndef EXT_AUDIO_GAIN_Q8
#define EXT_AUDIO_GAIN_Q8 64
#endif

// SRAM the core keeps for good: the main CPU's most read pages of program ROM
// (see s18_start). A fixed arena, so that its cost shows at link time, and the heap
// the drivers need is never taken.
#ifndef S18_ARENA_SIZE
#define S18_ARENA_SIZE (31 * 1024)
#endif

static int16_t audioBuf[2 * SAMPLES_PER_FRAME]; // stereo, interleaved
static bool audioPending = false;              // a frame's sound is made (or being made), not pushed yet

// The sound board on core1: core1 only feeds the display from DMA interrupts
// and runs a background task in between (pico_shared's
// video_output_set_background_task), so the sound board runs there, a frame
// at a time: core0 runs the main CPU's frame and posts its latch writes and
// interrupts, core1 makes the frame's sound, and core0 pushes it two frames
// later: the sound board takes up to 7 ms of a frame, and core0 must never
// wait for it at the start of a frame, when the display is to be fed.
extern "C" void video_output_set_background_task(void (*task)(void));

// What the board is showing.
enum class State
{
    NoSets,  // no SD card, no complete ROM set, or no PSRAM: what is missing
    Chooser, // both sets are there: which one
    Game,    // a set is running
    Failed,  // a set could not be started: the reason, until a button
};
static State state = State::NoSets;

static bool sdOk = false;
static int available[S18_SET_COUNT]; // per set: the variant that can be played, or -1
static int navailable = 0;
static s18_files_t probed[S18_SET_COUNT];
static int running = -1;
#if S18_FRAME_STATS
static volatile uint32_t soundMaxUs = 0; // core1's longest frame of sound

// Where one round of the main loop spent its time, from the pace to the next
// pace, in us; and the longest of the window.
static struct round_t
{
    uint32_t total, wait, run, post, begin, draw, push, pushWait, guard, frame;
} round_, worstRound;
static uint32_t roundStart = 0;
static uint32_t over = 0;      // rounds longer than a display frame in the window
static uint32_t guardSum = 0;  // the flashing guard's share of drawing in the window
static uint32_t gameFrame = 0; // frames since the set was started
#endif
static bool showSettings = false;
static uint32_t fps = 0;
static uint64_t lastFrameUs = 0;
static s18_pads_t pads;

// ---------------------------------------------------------------------------
// Settings menu wiring.
//
// Positional, indexed by MenuSettingsIndex - append only, never reorder.
// 1 = shown, 0 = hidden, -1 = never shown. 0 and -1 differ only for Exit, Save/
// Restore state and Reset, which the in-game menu shows unless they are -1.
// C++ designated initializers may not skip members, so every entry up to the
// last one used is listed.
//
// Two tables: with both sets on the card "Quit game" returns to the set menu;
// with one there is nothing to quit to.
// ---------------------------------------------------------------------------
#define S18_VISIBILITY(canQuit, runs)                                                     \
    {                                                                                     \
        [MOPT_EXIT_GAME] = (canQuit) ? 1 : -1, /* back to the set menu */                 \
        [MOPT_RESET_GAME] = (runs) ? 1 : -1,                                              \
        [MOPT_REBOOT_TO_LOADER] = BOOTLOADER_BUILD, /* the bootloader's picker */         \
        [MOPT_SAVE_RESTORE_STATE] = -1,             /* no save states */                  \
        [MOPT_SCREENMODE] = 1,                                                            \
        [MOPT_SCANLINES] = 0, /* covered by the screen modes */                           \
        [MOPT_SCANLINE_TYPE] = 1,                                                         \
        [MOPT_FPS_OVERLAY] = 1,                                                           \
        [MOPT_AUDIO_ENABLE] = 1,                                                          \
        [MOPT_FRAMESKIP] = 0,                                                             \
        [MOPT_DISPLAY_MODE] = ENABLEDVI,                                                  \
        [MOPT_EXTERNAL_AUDIO] = EXT_AUDIO_IS_ENABLED,                                     \
        [MOPT_FONT_COLOR] = 1,                                                            \
        [MOPT_FONT_BACK_COLOR] = 1,                                                       \
        [MOPT_FRUITJAM_VUMETER] = ENABLE_VU_METER,                                        \
        [MOPT_VOLUME_CONTROL] = FRENS_VOLUME_CONTROL,                                     \
        [MOPT_DMG_PALETTE] = 0,            /* Game Boy */                                 \
        [MOPT_BORDER_MODE] = 0,            /* Game Boy */                                 \
        [MOPT_RAPID_FIRE_ON_A] = 0,                                                       \
        [MOPT_RAPID_FIRE_ON_B] = 1,        /* NES B: button 1 */                          \
        [MOPT_AUTO_INSERT_FDS_DISK_A] = 0, /* Famicom Disk System */                      \
        [MOPT_AUTO_SWAP_FDS_DISK] = 0,     /* Famicom Disk System */                      \
        [MOPT_FDS_DISK_SWAP] = 0,          /* Famicom Disk System */                      \
        [MOPT_OVERCLOCK] = 0,              /* the clock is fixed (see above) */           \
        [MOPT_FM_AUDIO] = 0,               /* Master System YM2413 */                     \
        [MOPT_ENTER_BOOTSEL_MODE] = 1,                                                    \
        [MOPT_CONTROLLER_TEST] = 1,                                                       \
        [MOPT_RECENT_GAMES] = 0,  /* ROM browser only */                                  \
        [MOPT_USB_DRIVE_MODE] = 0, /* shown regardless: FRENS_FORCE_USB_MSC_IN_SETTINGS */ \
        [MOPT_CASSETTE] = 0,      /* TI-99/4A */                                          \
        [MOPT_DISK] = 0,          /* TI-99/4A */                                          \
        [MOPT_SERIAL_KEYBOARD] = 0, /* TI-99/4A */                                        \
        [MOPT_SPRITE_LIMIT] = 0,  /* NES */                                               \
        [MOPT_MENU_OVERSCAN] = 0, /* shown regardless: listed below the menu colors */    \
        [MOPT_GENESIS_PAD] = 0,   /* Genesis */                                           \
        [MOPT_NES_PALETTE] = 0,   /* NES */                                               \
        [MOPT_BUTTON_LAYOUT] = 1, /* NES or SNES: pads with four face buttons */          \
        [MOPT_TATE_MODE] = 0,     /* the vertical games': set when one runs */            \
        [MOPT_DISABLE_PSRAM] = 0, /* the game needs PSRAM */                              \
        [MOPT_DATE_TIME] = 0,     /* ROM browser only */                                  \
        [MOPT_TEAR_FREE] = 0,                                                             \
        [MOPT_REBOOT] = 0,        /* shown regardless */                                  \
        [MOPT_BOX_ART] = !(runs), /* pictures in the list of games */                     \
        [MOPT_MENU_TUNE] = 1,     /* no ROM browser that offers it */                     \
    }

static int8_t visibilityQuit[MOPT_COUNT] = S18_VISIBILITY(1, 1);
static int8_t visibilityOnly[MOPT_COUNT] = S18_VISIBILITY(0, 1);
static const int8_t visibilityList[MOPT_COUNT] = S18_VISIBILITY(0, 0);

// The 8:7 modes stretch NES pixels; the board's are square-ish, so only the
// 1:1 modes are offered.
const uint8_t g_available_screen_modes_ct[] = {
    0, // SCANLINE_8_7
    0, // NOSCANLINE_8_7
    1, // SCANLINE_1_1
    1, // NOSCANLINE_1_1
};

// ---------------------------------------------------------------------------
// Framebuffer access: a contiguous 16-bit RGB555 buffer of 320x240 pixels.
// Except for a vertical game with Tate off: there the canvas is as tall as the
// upright picture, 240x320, and the driver scales its rows to the 480 lines of
// the display (hstx_setFrameSize), so no row is left out. It is the same
// memory, exactly. As in pico-toaplan.
// ---------------------------------------------------------------------------
#define TALL_W SCREENHEIGHT
#define TALL_H SCREENWIDTH
static int fbWidth = SCREENWIDTH; // the canvas, and its stride
static int fbHeight = SCREENHEIGHT;

// Switches between the 320x240 canvas and the tall one. Returns true when it
// changed, which leaves the screen black.
static bool setTallCanvas(bool tall)
{
    const int w = tall ? TALL_W : SCREENWIDTH;
    const int h = tall ? TALL_H : SCREENHEIGHT;
    if (w == fbWidth && h == fbHeight)
        return false;
    // read with the other stride, the old picture would show as noise
    memset(hstx_getframebuffer(), 0, SCREENWIDTH * SCREENHEIGHT * sizeof(uint16_t));
    if (!hstx_setFrameSize(w, h))
        panic("hstx_setFrameSize(%d, %d) failed\n", w, h);
    fbWidth = w;
    fbHeight = h;
    return true;
}

// The 320x240 canvas for the settings menu, with the picture of the game on it:
// it stays visible behind the menu. Right after the display has shown a whole
// picture: this takes about as long as it is blanked then, a millisecond.
static void menuCanvas()
{
    if (fbWidth == SCREENWIDTH && fbHeight == SCREENHEIGHT)
        return;
    Frens::waitForVSync();
    if (!hstx_setFrameSize(SCREENWIDTH, SCREENHEIGHT))
        panic("hstx_setFrameSize(%d, %d) failed\n", SCREENWIDTH, SCREENHEIGHT);
    ArcadeUi::toMenuCanvas((uint16_t *)hstx_getframebuffer(), fbWidth, fbHeight);
    fbWidth = SCREENWIDTH;
    fbHeight = SCREENHEIGHT;
}

static inline uint16_t *fbLine(int line)
{
    return hstx_getlineFromFramebuffer(line);
}

// How the running game's picture lies on the canvas. A vertical game with Tate
// off is turned up. For a monitor on its side the raster is right as it is when
// the monitor is turned as the cabinet's was, clockwise for Hammer Away
// (MAME's ROT90; its bottom on the left, MOPT_TATE_MODE 1) and the other way
// for Desert Breaker (ROT270; 2), and goes half round otherwise.
static s18_view_t currentView()
{
    const int rot = running >= 0 ? s18_sets[running].rot : 0;
    if (!rot)
        return S18_VIEW_RASTER;
    if (settings.flags.tateMode != 1 && settings.flags.tateMode != 2)
        return S18_VIEW_UPRIGHT;
    return (settings.flags.tateMode == 1) == (rot == S18_ROT90) ? S18_VIEW_RASTER : S18_VIEW_TURNED;
}

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
}

// ---------------------------------------------------------------------------
// Text on the framebuffer, for the FPS overlay; the pages and the game list
// are pico_shared's (arcade_ui.h, carousel.h), in the graphical menu's look.
// ---------------------------------------------------------------------------
// col/row in 8x8 cells of the canvas (40x30); col < 0 centres the text.
static void overlayText(int col, int row, const char *s, uint16_t fg, uint16_t bg)
{
    const int cols = SCREENWIDTH / FONT_CHAR_WIDTH;
    const int len = (int)strlen(s);
    if (col < 0)
        col = (len < cols) ? (cols - len) / 2 : 0;
    for (int i = 0; i < len && col + i < cols; i++)
    {
        char c = s[i];
        if (c < FONT_FIRST_ASCII || c >= FONT_FIRST_ASCII + FONT_N_CHARS)
            c = ' ';
        for (int line = 0; line < FONT_CHAR_HEIGHT; line++)
        {
            uint16_t *dst = fbLine(row * FONT_CHAR_HEIGHT + line) + (col + i) * FONT_CHAR_WIDTH;
            // leftmost pixel in the low bit
            char slice = getcharslicefrom8x8font(c, line);
            for (int bit = 0; bit < FONT_CHAR_WIDTH; bit++, slice >>= 1)
                *dst++ = (slice & 1) ? fg : bg;
        }
    }
}

#define PROGRAM "picoSystem18"

static void setDir(int set, char *buf, size_t n)
{
    snprintf(buf, n, ROMROOT "/%s", s18_sets[set].folder);
}

// No SD card, or no complete ROM set: the folders, and what is missing.
static const char NO_SETS_MORE[] = ", with USB drive mode";
static void drawNoSetsScreen()
{
    char buf[48];
    int row = 3;

    setTallCanvas(false); // the pages and the game list are drawn on the 320x240 canvas
    ArcadeUi::page(PROGRAM);
    ArcadeUi::settingsLine(NO_SETS_MORE);
    if (!Frens::isPsramEnabled())
    {
        ArcadeUi::text(1, row++, "This board has no PSRAM.", MenuGfx::WARN);
        row++;
        ArcadeUi::text(1, row++, "The game needs a board with", MenuGfx::TEXT);
        ArcadeUi::text(1, row++, "PSRAM, such as the Adafruit Fruit", MenuGfx::TEXT);
        ArcadeUi::text(1, row++, "Jam or the Pimoroni Pico Plus 2.", MenuGfx::TEXT);
    }
    else if (!sdOk)
    {
        ArcadeUi::text(1, row++, "No SD card found.", MenuGfx::WARN);
    }
    else
    {
        ArcadeUi::text(1, row++, "No complete ROM set found.", MenuGfx::WARN);
        row++;
        ArcadeUi::text(1, row++, "Copy MAME's zips, as they are or", MenuGfx::TEXT);
        ArcadeUi::text(1, row++, "unzipped, each to its folder:", MenuGfx::TEXT);
        for (int s = 0; s < S18_SET_COUNT; s++)
        {
            snprintf(buf, sizeof(buf), "%s.zip -> %s", s18_sets[s].mameset, s18_sets[s].folder);
            ArcadeUi::text(3, row++, buf, MenuGfx::FOLDER);
        }
        ArcadeUi::text(1, row++, "in " ROMROOT, MenuGfx::TEXT);
        for (int s = 0; s < S18_SET_COUNT && row < 24; s++)
        {
            if (!probed[s])
                continue;
            // a set partly there: what it lacks
            const s18_set_info_t *si = &s18_sets[s];
            const int v = s18_variant_nearest((s18_set_id_t)s, probed[s]);
            const s18_files_t missing = s18_variant_files((s18_set_id_t)s, v) & ~probed[s];
            row++;
            snprintf(buf, sizeof(buf), "%s lacks:", si->folder);
            ArcadeUi::text(1, row++, buf, MenuGfx::TEXT);
            int shown = 0, n = 0;
            for (int i = 0; i < si->nfiles; i++)
            {
                if (!(missing & ((s18_files_t)1 << i)))
                    continue;
                n++;
                if (shown < 6 && row < 25)
                {
                    snprintf(buf, sizeof(buf), "  %s", si->files[i].name);
                    ArcadeUi::text(1, row++, buf, MenuGfx::FOLDER);
                    shown++;
                }
            }
            if (n > shown && row < 25)
            {
                snprintf(buf, sizeof(buf), "  ...and %d more", n - shown);
                ArcadeUi::text(1, row++, buf, MenuGfx::TEXT);
            }
        }
    }
}

// A set whose files looked complete could not be started.
static void drawFailedScreen(int set, const char *why)
{
    setTallCanvas(false); // the pages and the game list are drawn on the 320x240 canvas
    ArcadeUi::failed(PROGRAM, s18_sets[set].title, why);
}

// ---------------------------------------------------------------------------
// The screen while a set loads from the SD card (a few seconds): its title,
// its version and a bar that the loader fills (s18_load_progress).
// ---------------------------------------------------------------------------
static void drawLoadingScreen(int set)
{
    setTallCanvas(false); // the pages and the game list are drawn on the 320x240 canvas
    ArcadeUi::loading(s18_sets[set].title, s18_sets[set].variant_name[available[set]]);
}

// ---------------------------------------------------------------------------
// The set menu, when more than one set is on the card (from pico-salamander).
// ---------------------------------------------------------------------------

// LASTSET.TXT holds the folder's name of the game played last.
static int readLastSet()
{
#ifdef S18_FORCE_SET
    // a build for timing on the board (CMake S18_FORCE_SET, as pico-cps1's
    // CPS_FORCE_SET): this set, after the carousel's wait, whatever was played
    // last
    for (int s = 0; s < S18_SET_COUNT; s++)
        if (strcmp(S18_FORCE_SET, s18_sets[s].folder) == 0)
            return s;
#endif
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    int set = 0;
    char name[16] = {};
    UINT br = 0;
    if (fil && f_open(fil, LASTSET_FILE, FA_READ) == FR_OK)
    {
        if (f_read(fil, name, sizeof(name) - 1, &br) == FR_OK)
            for (int s = 0; s < S18_SET_COUNT; s++)
                if (strcmp(name, s18_sets[s].folder) == 0)
                    set = s;
        f_close(fil);
    }
    Frens::f_free(fil);
    return set;
}

static void writeLastSet(int set)
{
    if (!sdOk || S18_TOUR || readLastSet() == set)
        return;
#if FRENS_ATTRACT_APP
    if (Frens::attractActive())
        return; // attract mode's pick, not the player's
#endif
    f_mkdir(GAMESAVEDIR);
    f_mkdir(SAVEDIR);
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    const char *name = s18_sets[set].folder;
    UINT bw = 0;
    if (fil && f_open(fil, LASTSET_FILE, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK)
    {
        f_write(fil, name, (UINT)strlen(name), &bw);
        f_close(fil);
    }
    Frens::f_free(fil);
}

// The set menu is pico_shared's game carousel: the title screen of each set
// (carousel_art.c, from tools/carousel_frames.sh and pico_shared/tools/
// mkcarousel.py) with its title and version.
static const uint16_t *const carouselPics[] = {CAROUSEL_ART_TABLE(CAROUSEL_PIC)};
static_assert(sizeof(carouselPics) / sizeof(carouselPics[0]) == S18_SET_COUNT, "a picture per set");

static bool carouselListed(int s) { return available[s] >= 0; }
static const uint16_t *carouselPicture(int s) { return carouselPics[s]; }
static const char *carouselTitle(int s) { return s18_sets[s].title; }
static const char *carouselSubtitle(int s) { return s18_sets[s].variant_name[available[s]]; }

static const CarouselPort carousel = {"picoSystem18", S18_SET_COUNT, CHOOSER_TIMEOUT_FRAMES, carouselListed,
                                      carouselPicture, carouselTitle, carouselSubtitle, fbLine};

// The pad as the carousel's buttons
static uint32_t carouselButtons(uint32_t p)
{
    uint32_t b = 0;
    if (p & S18_PAD_UP)
        b |= CAROUSEL_UP;
    if (p & S18_PAD_DOWN)
        b |= CAROUSEL_DOWN;
    if (p & S18_PAD_LEFT)
        b |= CAROUSEL_LEFT;
    if (p & S18_PAD_RIGHT)
        b |= CAROUSEL_RIGHT;
    if (p & (S18_PAD_A | S18_PAD_START))
        b |= CAROUSEL_PLAY;
    if (p & ~(uint32_t)(S18_PAD_UP | S18_PAD_DOWN | S18_PAD_LEFT | S18_PAD_RIGHT | S18_PAD_A | S18_PAD_START))
        b |= CAROUSEL_OTHER;
    return b;
}

// ---------------------------------------------------------------------------
// ROM loading through FatFs
// ---------------------------------------------------------------------------
static int ffListDir(void *ctx, const char *dir, s18_dir_cb cb, void *arg)
{
    (void)ctx;
    DIR *d = (DIR *)Frens::f_malloc(sizeof(DIR));
    FILINFO *fno = (FILINFO *)Frens::f_malloc(sizeof(FILINFO));
    int ok = 0;
    if (d && fno && f_opendir(d, dir) == FR_OK)
    {
        ok = 1;
        while (f_readdir(d, fno) == FR_OK && fno->fname[0])
            cb(arg, fno->fname, (uint32_t)fno->fsize, (fno->fattrib & AM_DIR) ? 1 : 0);
        f_closedir(d);
    }
    Frens::f_free(fno);
    Frens::f_free(d);
    return ok;
}

static void *ffOpen(void *ctx, const char *path)
{
    (void)ctx;
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    if (fil && f_open(fil, path, FA_READ) == FR_OK)
        return fil;
    Frens::f_free(fil);
    return nullptr;
}

static uint32_t ffSize(void *ctx, void *file)
{
    (void)ctx;
    return (uint32_t)f_size((FIL *)file);
}

static int ffReadAt(void *ctx, void *file, uint32_t ofs, void *buf, uint32_t len)
{
    (void)ctx;
    UINT br = 0;
    if (f_lseek((FIL *)file, ofs) != FR_OK || f_read((FIL *)file, buf, len, &br) != FR_OK)
        return -1;
    return (int)br;
}

static void ffClose(void *ctx, void *file)
{
    (void)ctx;
    f_close((FIL *)file);
    Frens::f_free(file);
}

// The loader's scratch buffers go where f_malloc puts them: PSRAM, or the SRAM
// heap on a board without.
static void *ffAlloc(void *ctx, uint32_t size)
{
    (void)ctx;
    return Frens::f_malloc(size);
}

static void ffFree(void *ctx, void *p)
{
    (void)ctx;
    Frens::f_free(p);
}

static const s18_io_t romIo = {nullptr, ffListDir, ffOpen, ffSize, ffReadAt, ffClose, ffAlloc, ffFree};

// ---------------------------------------------------------------------------
// Memory: the arena (SRAM) and PSRAM
// ---------------------------------------------------------------------------
static uint8_t __attribute__((aligned(4))) arena[S18_ARENA_SIZE];
static uint32_t arenaUsed = 0;
static uint32_t arenaKept = 0; // what s18_alloc keeps at boot; a start takes the rest

// What the core keeps in SRAM: from the arena, while it lasts.
static void *fastAlloc(uint32_t size)
{
    size = (size + 3) & ~3u;
    if (arenaUsed + size > sizeof(arena))
        return nullptr;
    void *p = arena + arenaUsed;
    arenaUsed += size;
    return p;
}

// NULL when there is no room (Frens::f_malloc() would panic).
static void *psramAlloc(uint32_t size)
{
    return Frens::isPsramEnabled() ? PicoPlusPsram::getInstance().Malloc(size) : nullptr;
}

static void psramFree(void *p)
{
    Frens::f_free(p);
}

// ---------------------------------------------------------------------------
// Before initAll(): no restart of picoSystem18 is a ROM picked in the browser
// (the SDK's watchdog_enable() mark, which initAll() takes for one).
// ---------------------------------------------------------------------------
static void clearRestartMark()
{
    watchdog_hw->scratch[4] = 0;
}

// ---------------------------------------------------------------------------
// The sets that can be played: complete on the card
// ---------------------------------------------------------------------------

// The probe on the screen: a row per set, filled in as its files are looked
// for (reading the card can take seconds on some boards).
#define PROBE_ROW 6 // the first set's row

static void drawProbeScreen()
{
    setTallCanvas(false); // the pages and the game list are drawn on the 320x240 canvas
    ArcadeUi::page(PROGRAM);
    ArcadeUi::text(1, 3, "Looking for the games in " ROMROOT, MenuGfx::TEXT);
}

static void drawProbeRow(int set, const char *status, MenuGfx::Ink ink)
{
    ArcadeUi::text(1, PROBE_ROW + set, s18_sets[set].title, ink, status);
}

// The sets that can be played. Without PSRAM nothing can run: the card is
// not read, and the screen says so (drawNoSetsScreen).
static void probeSets()
{
    char dir[48];
    navailable = 0;
    if (!sdOk || !Frens::isPsramEnabled())
    {
        for (int s = 0; s < S18_SET_COUNT; s++)
        {
            available[s] = -1;
            probed[s] = 0;
        }
        return;
    }
    drawProbeScreen();
    for (int s = 0; s < S18_SET_COUNT; s++)
    {
        drawProbeRow(s, "looking...", MenuGfx::SOFT);
        setDir(s, dir, sizeof(dir));
        probed[s] = s18_probe((s18_set_id_t)s, &romIo, dir);
        available[s] = s18_variant_found((s18_set_id_t)s, probed[s]);
        if (available[s] >= 0)
        {
            navailable++;
            printf("%-17s %s (%s)\n", s18_sets[s].title, s18_sets[s].variant_set[available[s]],
                   s18_sets[s].variant_name[available[s]]);
            drawProbeRow(s, "found", MenuGfx::TEXT);
        }
        else
        {
            printf("%-17s not found (%d files of it)\n", s18_sets[s].title, __builtin_popcountll(probed[s]));
            drawProbeRow(s, "not found", MenuGfx::SOFT);
        }
    }
}

// ---------------------------------------------------------------------------
// The DIP switches: rows of the settings menu while a set runs
// (menuSetEmulatorOptions in menu.h), kept in a file per set,
// GAMESAVEDIR/SYSTEM18/<folder>.DIP, with a line per variant,
// "mwalkd=ff fd 00": DSW1, DSW2 and the port's own options (S18_DIP_OPTS), in
// hex; a line without the options takes the options' defaults. Saving a change
// of a switch restarts the game, which then sees the switches from its start;
// an option applies at once.
// ---------------------------------------------------------------------------
static void dipPath(char *buf, size_t n, int set)
{
    snprintf(buf, n, SAVEDIR "/%s.DIP", s18_sets[set].folder);
}

static const s18_dip_t *dips = nullptr;
static int ndips = 0;
static uint8_t dipPorts[S18_DIP_PORTS];
static bool dipsChanged = false; // a row was changed in the menu
static bool dipsReset = false;   // ... and a DIP switch with it, not only an option
// The rows a set can have, eight: dipGets/dipSets below. pico_shared's menu
// takes up to MENU_MAX_EMULATOR_OPTIONS; the array is not that long, which
// would only cost SRAM.
#define DIP_ROWS 8
static_assert(DIP_ROWS <= MENU_MAX_EMULATOR_OPTIONS, "the settings menu shows every row");
static MenuEmulatorOption dipOptions[DIP_ROWS];

// What the file holds per variant of the set; have[v]: it holds variant v.
static void readDipFile(int set, uint8_t ports[][S18_DIP_PORTS], bool *have)
{
    if (!sdOk)
        return;
    char path[48];
    dipPath(path, sizeof(path), set);
    char text[S18_MAX_VARIANTS * 24];
    UINT n = 0;
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    if (fil && f_open(fil, path, FA_READ) == FR_OK)
    {
        if (f_read(fil, text, sizeof(text) - 1, &n) != FR_OK)
            n = 0;
        f_close(fil);
    }
    Frens::f_free(fil);
    text[n] = 0;
    for (char *line = strtok(text, "\r\n"); line; line = strtok(nullptr, "\r\n"))
    {
        char *p = strchr(line, '=');
        if (!p)
            continue;
        *p++ = 0;
        for (int v = 0; v < s18_sets[set].nvariants; v++)
        {
            if (strcmp(line, s18_sets[set].variant_set[v]))
                continue;
            uint8_t got[S18_DIP_PORTS];
            int i = 0;
            for (; i < S18_DIP_PORTS; i++)
            {
                char *end;
                const unsigned long x = strtoul(p, &end, 16);
                if (end == p || x > 0xff)
                    break;
                got[i] = (uint8_t)x;
                p = end;
            }
            if (i >= S18_DIP_OPTS)
            {
                for (; i < S18_DIP_PORTS; i++)
                    got[i] = s18_sets[set].dsw[i];
                memcpy(ports[v], got, sizeof(got));
                have[v] = true;
            }
        }
    }
}

// The running variant's switches; the lines of the set's other variants stay.
static void saveDips()
{
    if (!sdOk)
        return;
    const s18_set_info_t *si = &s18_sets[running];
    uint8_t ports[S18_MAX_VARIANTS][S18_DIP_PORTS];
    bool have[S18_MAX_VARIANTS] = {};
    readDipFile(running, ports, have);
    memcpy(ports[available[running]], dipPorts, sizeof(dipPorts));
    have[available[running]] = true;

    char path[48];
    dipPath(path, sizeof(path), running);
    f_mkdir(GAMESAVEDIR);
    f_mkdir(SAVEDIR);
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    if (fil && f_open(fil, path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK)
    {
        for (int v = 0; v < si->nvariants; v++)
        {
            if (!have[v])
                continue;
            char line[32];
            const int n = snprintf(line, sizeof(line), "%s=%02x %02x %02x\n", si->variant_set[v],
                                   ports[v][S18_DIP_DSW1], ports[v][S18_DIP_DSW2], ports[v][S18_DIP_OPTS]);
            UINT bw;
            f_write(fil, line, n, &bw);
        }
        f_close(fil);
    }
    Frens::f_free(fil);
}

template <int K>
static int dipGet()
{
    return s18_dip_choice(&dips[K], dipPorts);
}

// Called for every row on SAVE, in order. The file is written at the last row,
// not when the menu returns: saving a change of Disable PSRAM restarts the
// board from within the menu.
template <int K>
static void dipSet(int choice)
{
    const uint8_t was = dipPorts[dips[K].port];
    s18_dip_select(&dips[K], dipPorts, choice);
    if (dipPorts[dips[K].port] != was)
    {
        dipsChanged = true;
        if (dips[K].port != S18_DIP_OPTS)
            dipsReset = true;
    }
    if (K == ndips - 1 && dipsChanged)
        saveDips();
}

static int (*const dipGets[DIP_ROWS])(void) = {
    dipGet<0>, dipGet<1>, dipGet<2>, dipGet<3>, dipGet<4>, dipGet<5>, dipGet<6>, dipGet<7>,
};
static void (*const dipSets[DIP_ROWS])(int) = {
    dipSet<0>, dipSet<1>, dipSet<2>, dipSet<3>, dipSet<4>, dipSet<5>, dipSet<6>, dipSet<7>,
};

// The rows of the variant just started, and the values kept for it. What the
// file holds that is not a choice of a row is left at its default.
static void startDips(int set, int variant)
{
    dips = s18_variant_dips((s18_set_id_t)set, variant, &ndips);
    dipsChanged = dipsReset = false;

    uint8_t defaults[S18_DIP_PORTS];
    s18_dip_defaults((s18_set_id_t)set, variant, defaults);
    memcpy(dipPorts, defaults, sizeof(dipPorts));

    uint8_t saved[S18_MAX_VARIANTS][S18_DIP_PORTS];
    bool have[S18_MAX_VARIANTS] = {};
    readDipFile(set, saved, have);
    for (int k = 0; k < ndips; k++)
    {
        const int choice = have[variant] ? s18_dip_choice(&dips[k], saved[variant]) : -1;
        if (choice >= 0)
            s18_dip_select(&dips[k], dipPorts, choice);
        dipOptions[k] = {dips[k].label, dips[k].help, dips[k].count, dips[k].names,
                         s18_dip_choice(&dips[k], defaults), dipGets[k], dipSets[k]};
    }
    uint32_t restartRows = 0; // the switches of the board, not the options
    for (int k = 0; k < ndips; k++)
        if (dips[k].port != S18_DIP_OPTS)
            restartRows |= 1u << k;
    menuSetEmulatorOptions(dipOptions, ndips, restartRows);
    s18_set_dips(dipPorts);
}

// ---------------------------------------------------------------------------
// Starting a set
// ---------------------------------------------------------------------------
static void waitSound();
static bool bordersValid = false; // the rows or columns around the picture are black

// The data of the set started last, built in PSRAM: freed before another set
// is loaded (the machine is not running then).
static const uint8_t *psramParts[S18_P_COUNT];

static void freePsramParts()
{
    for (int p = 0; p < S18_P_COUNT; p++)
    {
        if (psramParts[p])
            psramFree((void *)psramParts[p]);
        psramParts[p] = nullptr;
    }
}

// ---------------------------------------------------------------------------
// The flash part: a set whose data does not fit PSRAM (Desert Breaker: 10.7
// MB) has its program and its sound data, 2.8 MB, copied into flash, where the
// 68000 and the sound board read them through the XIP cache, as they read
// PSRAM; the graphics stay in PSRAM. A header in the first sector names the
// set, its version, its source files and the data's CRC: the copy is made
// again only when something else was written there (pico-bootLoader flashing a
// larger application, an emulator's ROM in flash).
//
// It is the flash after the program and its settings sector, as pico_shared
// places a ROM in flash on a board without PSRAM, to the end of the chip (up
// to the 16 MB XIP reaches). It is written while no game runs: core1 then runs
// only the display's interrupt and the sound board's idle check, from SRAM
// (pico_shared's flash progress screen relies on the same). After pico-cps1.
// ---------------------------------------------------------------------------
#define FLASH_PART_MAGIC 0x38315353u // "SS18"
#define FLASH_PART_LAYOUT 1u         // the parts' format (s18_load.c); a change invalidates the copy
#define FLASH_PART_HEADER 4096u      // a sector for the header, the data after it
#define FLASH_PARTS ((1u << S18_P_MAIN) | (1u << S18_P_SOUND))

struct FlashPartHeader
{
    uint32_t magic, layout;
    char folder[16];
    uint32_t variant;
    uint32_t size[S18_P_COUNT]; // of the parts there, one after another
    uint32_t crcFiles;          // the source files' CRCs
    uint32_t crcData;           // the data as written
};

static uintptr_t flashPart = 0;   // the header's XIP address, or 0: no room
static uint32_t flashPartRoom = 0; // the bytes for data after the header

static void openFlashPart()
{
    const uint32_t exp = Frens::storage_get_flash_jedec_id() & 0xff;
    const uint32_t chip = exp >= 20 && exp < 32 ? (1u << exp) : 0;
    const uintptr_t start = (FLASHPARAM_ADDRESS + FLASH_SECTOR_SIZE + 0xffff) & ~(uintptr_t)0xffff;
    uintptr_t end = XIP_BASE + (chip > 16u * 1024 * 1024 ? 16u * 1024 * 1024 : chip);
    if (end > XIP_BASE + FLASH_RESERVED_TOP)
        end -= FLASH_RESERVED_TOP;
    if (end <= start + FLASH_PART_HEADER)
        return;
    flashPart = start;
    flashPartRoom = (uint32_t)(end - start - FLASH_PART_HEADER) & ~0xfffu;
    printf("Flash for game data: %lu KB at 0x%08lx\n", (unsigned long)(flashPartRoom / 1024), (unsigned long)start);
}

// The header the set's parts in flash would have, without the data's CRC.
// Returns the data's size.
static uint32_t flashPartHeaderFor(FlashPartHeader *h, int set, int v)
{
    memset(h, 0, sizeof(*h));
    h->magic = FLASH_PART_MAGIC;
    h->layout = FLASH_PART_LAYOUT;
    strncpy(h->folder, s18_sets[set].folder, sizeof(h->folder) - 1);
    h->variant = (uint32_t)v;
    uint32_t sizes[S18_P_COUNT], total = 0;
    s18_part_sizes((s18_set_id_t)set, v, sizes);
    for (int p = 0; p < S18_P_COUNT; p++)
        if (FLASH_PARTS >> p & 1)
            total += h->size[p] = sizes[p];
    const s18_files_t f = s18_parts_files((s18_set_id_t)set, v, FLASH_PARTS);
    mz_ulong c = MZ_CRC32_INIT;
    for (int i = 0; i < s18_sets[set].nfiles; i++)
        if (f >> i & 1)
            c = mz_crc32(c, (const uint8_t *)&s18_sets[set].files[i].crc, 4);
    h->crcFiles = (uint32_t)c;
    return total;
}

// Whether flash holds the set's parts, whole.
static bool flashPartValid(int set, int v)
{
    if (!flashPart)
        return false;
    FlashPartHeader want;
    const uint32_t total = flashPartHeaderFor(&want, set, v);
    const FlashPartHeader *have = (const FlashPartHeader *)flashPart;
    if (total > flashPartRoom || memcmp(have, &want, offsetof(FlashPartHeader, crcData)) != 0)
        return false;
    return (uint32_t)mz_crc32(MZ_CRC32_INIT, (const uint8_t *)(flashPart + FLASH_PART_HEADER), total) == have->crcData;
}

// After a copy into flash the board restarts and starts the set at once:
// while flash is erased the interrupts are off (up to ~0.2 s a block), the USB
// host sends no frames, and on the Fruit Jam the onboard hub, and the
// controller behind it, then stay suspended (pico_shared's ROM writer does
// the same restart). The set to start goes in watchdog scratch 0 and 1 (the
// SDK uses 4-7, pico_shared 6 and 7 for pico-bootLoader), which a power cycle
// clears.
#define START_AFTER_RESTART FLASH_PART_MAGIC

static void __attribute__((noreturn)) restartToStart(int set)
{
    watchdog_hw->scratch[0] = START_AFTER_RESTART;
    watchdog_hw->scratch[1] = (uint32_t)set;
    printf("Restarting to start %s\n", s18_sets[set].title);
    sleep_ms(20); // the message out
    // watchdog_enable(): pico-bootLoader resumes the application after it
    watchdog_enable(1, true);
    while (true)
        tight_loop_contents();
}

// The set the board restarted for, or -1.
static int takeRestartStart()
{
    if (watchdog_hw->scratch[0] != START_AFTER_RESTART)
        return -1;
    watchdog_hw->scratch[0] = 0;
    const uint32_t set = watchdog_hw->scratch[1];
    return set < (uint32_t)S18_SET_COUNT ? (int)set : -1;
}

// Builds the parts in PSRAM, which has room for them while no game does, and
// copies them into flash with pico_shared's progress screen; the header last,
// so that an interrupted copy is not taken for a whole one. nullptr when done,
// else what went wrong (the failure screen's line).
static const char *writeFlashPart(int set, int v, const char *dir)
{
    FlashPartHeader h;
    const uint32_t total = flashPartHeaderFor(&h, set, v);
    if (!flashPart || total > flashPartRoom)
        return "It needs more flash than this board has.";
    const uint8_t *parts[S18_P_COUNT];
    uint32_t sizes[S18_P_COUNT];
    s18_load_progress = ArcadeUi::loadingBar;
    const s18_files_t got =
        s18_load((s18_set_id_t)set, v, &romIo, dir, psramAlloc, psramFree, FLASH_PARTS, parts, sizes);
    s18_load_progress = nullptr;
    if (got != s18_parts_files((s18_set_id_t)set, v, FLASH_PARTS))
        return "Its files could not be read.";
    const uint32_t ofs = (uint32_t)(flashPart - XIP_BASE), span = (FLASH_PART_HEADER + total + 0xfff) & ~0xfffu;
    printf("Copying the program and the sound data of %s into flash: %lu KB\n", s18_sets[set].title,
           (unsigned long)(total / 1024));
    Frens::flashProgressBegin("Copying game data to flash memory", s18_sets[set].title);
    // Erased 64 KB at a time ahead of the data, the header's sector first;
    // programmed through SRAM in 4 KB pieces (while flash is programmed the
    // QMI is out of XIP mode, and PSRAM, on the same QMI, cannot be read). The
    // USB host stack is run between the steps, as pico_shared does when it
    // writes a ROM into flash (the interrupts are off during each).
    uint8_t *const bounce = (uint8_t *)bandBuf;
    const uint32_t STEP = 0x10000, PIECE = 4096;
    static_assert(sizeof(bandBuf) >= 4096, "the copy's bounce buffer");
    uint32_t erased = 0, at = FLASH_PART_HEADER; // in the flash part
    mz_ulong crc = MZ_CRC32_INIT;
    for (int p = 0; p < S18_P_COUNT; p++)
    {
        crc = sizes[p] ? mz_crc32(crc, parts[p], sizes[p]) : crc;
        static_assert(PIECE == 4096, "every part is a multiple of 8 KB");
        for (uint32_t k = 0; k < sizes[p]; k += PIECE, at += PIECE)
        {
            while (erased < span && erased < at + PIECE)
            {
                const uint32_t e = span - erased < STEP ? span - erased : STEP;
                Frens::flashEraseSafe(ofs + erased, e);
                tuh_task();
                erased += e;
            }
            memcpy(bounce, parts[p] + k, PIECE);
            Frens::flashProgramSafe(ofs + at, bounce, PIECE);
            tuh_task();
            if (((at + PIECE) & (STEP - 1)) == 0 || at + PIECE >= span)
                Frens::flashProgressUpdate(at + PIECE, span);
        }
    }
    for (int p = 0; p < S18_P_COUNT; p++)
        if (parts[p])
            psramFree((void *)parts[p]);
    h.crcData = (uint32_t)crc;
    memset(bounce, 0xff, 256);
    static_assert(sizeof(h) <= 256, "the header fits a page");
    memcpy(bounce, &h, sizeof(h));
    Frens::flashProgramSafe(ofs, bounce, 256);
    xip_cache_invalidate_range(ofs, span);
    const bool ok = flashPartValid(set, v);
    Frens::flashProgressEnd(ok);
    return ok ? nullptr : "It could not be copied into flash.";
}

// Whether the parts in the mask fit PSRAM as the loader takes them (each its
// own block, in order), with room for its scratch buffers: tried, then given
// back.
static bool partsFit(int set, int v, unsigned mask)
{
    uint32_t sizes[S18_P_COUNT];
    s18_part_sizes((s18_set_id_t)set, v, sizes);
    void *blk[S18_P_COUNT + 1] = {};
    bool ok = true;
    for (int p = 0; p < S18_P_COUNT && ok; p++)
        if ((mask >> p & 1) && sizes[p])
            ok = (blk[p] = psramAlloc(sizes[p])) != nullptr;
    if (ok)
        ok = (blk[S18_P_COUNT] = psramAlloc(96 * 1024)) != nullptr;
    for (void *b : blk)
        if (b)
            psramFree(b);
    return ok;
}

static void failSet(int set, const char *why)
{
    running = -1;
    drawFailedScreen(set, why);
    state = State::Failed;
}

static void startSet(int set)
{
    const int v = available[set];
    char dir[48];
    setDir(set, dir, sizeof(dir));
    const uint8_t *parts[S18_P_COUNT];
    uint32_t sizes[S18_P_COUNT];
    const uint64_t t0 = Frens::time_us();
    waitSound(); // the sound board is not running on core1 while it is set up
    drawLoadingScreen(set); // at once: the load takes some seconds
    freePsramParts();

    unsigned mask = S18_ALL_PARTS; // the parts for PSRAM
    if (!partsFit(set, v, mask))
    {
        mask &= ~FLASH_PARTS;
        if (!partsFit(set, v, mask))
            return failSet(set, "It does not fit this board's PSRAM.");
        if (!flashPartValid(set, v))
        {
            if (const char *why = writeFlashPart(set, v, dir))
                return failSet(set, why);
            restartToStart(set); // see restartToStart()
        }
    }
    s18_load_progress = ArcadeUi::loadingBar;
    const s18_files_t got = s18_load((s18_set_id_t)set, v, &romIo, dir, psramAlloc, psramFree, mask, parts, sizes);
    s18_load_progress = nullptr;
    if (got != s18_parts_files((s18_set_id_t)set, v, mask))
        return failSet(set, "Its files could not be read.");
    for (int p = 0; p < S18_P_COUNT; p++)
        psramParts[p] = parts[p];
    if (mask != S18_ALL_PARTS)
    {
        const FlashPartHeader *h = (const FlashPartHeader *)flashPart;
        uint32_t at = FLASH_PART_HEADER;
        for (int p = 0; p < S18_P_COUNT; p++)
            if (h->size[p])
            {
                parts[p] = (const uint8_t *)(flashPart + at);
                sizes[p] = h->size[p];
                at += sizes[p];
            }
        printf("%s: its program and sound data from flash\n", s18_sets[set].title);
    }
    arenaUsed = arenaKept;
    if (!s18_start((s18_set_id_t)set, v, parts, sizes, fastAlloc, psramAlloc))
        return failSet(set, "Not enough memory.");
    startDips(set, v);
    s18_sound_reset();
    s18_render_begin();
    running = set;
    // the Tate setting only for a vertical game
    visibilityOnly[MOPT_TATE_MODE] = visibilityQuit[MOPT_TATE_MODE] =
        s18_sets[set].rot ? 1 : 0;
    writeLastSet(set);
    printf("Started %s (%s) in %lu ms; SRAM arena %lu of %lu bytes (program pages %lu)\n", s18_sets[set].title,
           s18_sets[set].variant_set[v], (unsigned long)((Frens::time_us() - t0) / 1000), (unsigned long)arenaUsed,
           (unsigned long)sizeof(arena), (unsigned long)s18_fast_bytes());
#if S18_FRAME_STATS
    gameFrame = roundStart = 0;
#endif
    s18_pads_reset(&pads);
    pads.xy_b3 = s18_sets[set].nbuttons > 2; // A and X (by role): button 3, or 1 for a game without one
    bordersValid = false;
    state = State::Game;
}

// Whether starting the set means a copy into flash first.
static bool needsCopy(int set)
{
    return !partsFit(set, available[set], S18_ALL_PARTS) && !flashPartValid(set, available[set]);
}

static bool fromSplash = false; // the splash screen is still shown

static void enterChooser()
{
    running = -1;
    menuSetEmulatorOptions(nullptr, 0); // the DIP switches are those of a running set
    int sel = readLastSet();
    if (available[sel] < 0)
        for (int s = 0; s < S18_SET_COUNT; s++)
            if (available[s] >= 0)
                sel = s;
    s18_pads_reset(&pads);
    setTallCanvas(false); // the pages and the game list are drawn on the 320x240 canvas
    carouselBegin(carousel, sel);
    if (fromSplash)
        carouselReveal();
    fromSplash = false;
    state = State::Chooser;
}

// Where the board goes after booting, when a game is quit, or after a
// failure.
static void enterSets()
{
    if (navailable == 0)
    {
        state = State::NoSets;
        drawNoSetsScreen();
    }
    else if (navailable == 1)
    {
        for (int s = 0; s < S18_SET_COUNT; s++)
            if (available[s] >= 0)
                startSet(s);
    }
    else
    {
#if FRENS_ATTRACT_APP
        // pico-bootLoader attract mode: a random set, which the carousel
        // runs to before it starts; not one that would first be copied into
        // flash.
        if (Frens::attractActive())
        {
            bool ready[S18_SET_COUNT];
            int n = 0;
            for (int s = 0; s < S18_SET_COUNT; s++)
                n += ready[s] = available[s] >= 0 && !needsCopy(s);
            int pick = n ? (int)(get_rand_32() % (uint32_t)n) : -1;
            for (int s = 0; s < S18_SET_COUNT; s++)
                if (ready[s] && pick-- == 0)
                {
                    printf("Attract mode: set %d\n", s);
                    enterChooser();
                    carouselAttract(carousel, s);
                    return;
                }
        }
#endif
        enterChooser();
    }
}

// ---------------------------------------------------------------------------
// Audio: one frame of stereo samples to whichever sink is active.
//
// See pico-galagino's main.cpp (from pico-mooncresta): the I2S ring keeps a
// cushion of AUDIO_CUSHION samples in front of each frame's burst, refilled
// with silence when the sink has drained, and a frame pushes one sample less
// or more when the level drifts. The HDMI audio queue is clocked with the
// frames, so its level does not drift, but it holds little more than a frame
// (HSTX_AUDIO_DI_HIGH_WATERMARK; what comes on top is lost), while a frame's
// sound comes up to DRAW_LATE_MAX_US late when the drawing takes long. So it
// keeps a cushion too (HDMI_CUSHION), and takes a frame's sound in parts, as
// it has room (pumpSound()). Runs from SRAM.
// ---------------------------------------------------------------------------
#define AUDIO_CUSHION 768   // ~17 ms
#define AUDIO_TRIM_BAND 192 // drift tolerated before a frame is trimmed
#define HSTX_CUSHION 32     // ~0.7 ms, 8 packets: the LCD back-end's, and the menus'
#define HDMI_CUSHION 560    // ~13 ms
#define HDMI_FULL (HSTX_AUDIO_DI_HIGH_WATERMARK - 4) // packets of four samples

static inline int16_t applyGain(int x, int gainQ8)
{
    int32_t v = (x * gainQ8) >> 8;
    if (v > 32767)
        v = 32767;
    else if (v < -32768)
        v = -32768;
    return (int16_t)v;
}

static inline int ringQueued()
{
#if EXT_AUDIO_IS_ENABLED
    return I2S_AUDIO_RING_SIZE - 1 - EXT_AUDIO_GET_FREE();
#else
    return 0;
#endif
}

static inline void ringPut(int16_t l, int16_t r)
{
#if EXT_AUDIO_IS_ENABLED
    EXT_AUDIO_ENQUEUE_SAMPLE(l, r);
#else
    (void)l;
    (void)r;
#endif
}

#if S18_FRAME_STATS
static uint64_t audioSq; // the pushed samples' energy, for the loudness in the stats
static uint32_t audioN;
static uint32_t diLevelMin = UINT32_MAX, diLevelMax; // the HDMI audio queue at a push
#endif

#if FRENS_HDMI
// What the HDMI audio queue had no room for yet, of the last frame's sound.
static const int16_t *hdmiRest = nullptr;
static int hdmiRestN = 0;

// Gives the queue what it has room for. Called all through a frame.
static void __noinline __not_in_flash_func(pumpSound)()
{
    const bool mute = !settings.flags.audioEnabled;
    while (hdmiRestN > 0 && hstx_di_queue_get_level() < HDMI_FULL)
        for (int i = 0; i < 4 && hdmiRestN > 0; i++, hdmiRestN--, hdmiRest += 2)
        {
            const int16_t l = mute ? 0 : hdmiRest[0], r = mute ? 0 : hdmiRest[1];
#if ENABLE_VU_METER
            if (settings.flags.enableVUMeter)
                addSampleToVUMeter((int16_t)((l + r) / 2));
#endif
            hstx_push_audio_sample(applyGain(l, DVI_AUDIO_GAIN_Q8), applyGain(r, DVI_AUDIO_GAIN_Q8));
        }
}
#else
static inline void pumpSound() {}
#endif

// keep: buf stays as it is until the next call, so that a part of it can be
// pushed later
static void __noinline __not_in_flash_func(pushAudio)(const int16_t *buf, int n, bool keep)
{
    const bool mute = !settings.flags.audioEnabled;
#if S18_FRAME_STATS
    for (int i = 0; i < 2 * n; i++)
        audioSq += (uint32_t)(buf[i] * buf[i]);
    audioN += (uint32_t)(2 * n);
#endif

#if EXT_AUDIO_IS_ENABLED
    const bool ext = settings.flags.useExtAudio || Frens::isHeadPhoneJackConnected();
#else
    const bool ext = false;
#endif

    if (!ext)
    {
#if S18_FRAME_STATS
        const uint32_t lvl = hstx_di_queue_get_level();
        if (lvl < diLevelMin)
            diLevelMin = lvl;
        if (lvl > diLevelMax)
            diLevelMax = lvl;
#endif
#if FRENS_HDMI
        pumpSound(); // the last frame's, if any is left
        // Still no room: what is left goes to the PWM audio jack at least (a
        // DVI display takes no sound, and the queue stays full).
        for (; hdmiRestN > 0; hdmiRestN--, hdmiRest += 2)
            hstx_push_audio_sample(mute ? 0 : applyGain(hdmiRest[0], DVI_AUDIO_GAIN_Q8),
                                   mute ? 0 : applyGain(hdmiRest[1], DVI_AUDIO_GAIN_Q8));
        if (keep)
        {
            if (hstx_di_queue_get_level() == 0) // at the start, or after a hold-up
                for (int i = 0; i < HDMI_CUSHION; i++)
                    hstx_push_audio_sample(0, 0);
            hdmiRest = buf;
            hdmiRestN = n;
            pumpSound();
            return;
        }
#endif
        (void)keep;
        if (hstx_di_queue_get_level() == 0)
        {
            for (int i = 0; i < HSTX_CUSHION; i++)
                hstx_push_audio_sample(0, 0);
        }
        for (int i = 0; i < n; i++)
        {
            const int16_t l = mute ? 0 : buf[2 * i], r = mute ? 0 : buf[2 * i + 1];
#if ENABLE_VU_METER
            if (settings.flags.enableVUMeter)
                addSampleToVUMeter((int16_t)((l + r) / 2));
#endif
            hstx_push_audio_sample(applyGain(l, DVI_AUDIO_GAIN_Q8), applyGain(r, DVI_AUDIO_GAIN_Q8));
        }
        return;
    }

    // the cushion and the drift trim, see above
    const int queued = ringQueued();
    int repeat = 0;
    if (queued < AUDIO_CUSHION / 4)
    {
        for (int i = queued; i < AUDIO_CUSHION; i++)
            ringPut(0, 0);
    }
    else if (queued > AUDIO_CUSHION + AUDIO_TRIM_BAND)
    {
        n--;
    }
    else if (queued < AUDIO_CUSHION - AUDIO_TRIM_BAND)
    {
        repeat = 1;
    }

    int16_t l = 0, r = 0;
    for (int i = 0; i < n; i++)
    {
        l = mute ? 0 : buf[2 * i];
        r = mute ? 0 : buf[2 * i + 1];
#if ENABLE_VU_METER
        if (settings.flags.enableVUMeter)
            addSampleToVUMeter((int16_t)((l + r) / 2));
#endif
        ringPut(applyGain(l, EXT_AUDIO_GAIN_Q8), applyGain(r, EXT_AUDIO_GAIN_Q8));
    }
    if (repeat)
        ringPut(applyGain(l, EXT_AUDIO_GAIN_Q8), applyGain(r, EXT_AUDIO_GAIN_Q8));
}

// ---------------------------------------------------------------------------
// The sound board on core1, see "The sound board on core1" above.
//
// Frames are handed over through SOUND_SLOTS slots, frame i in slot i mod
// SOUND_SLOTS, with three counters: core0 copies a frame's events into its
// slot and raises `posted`; core1 makes the sound of each frame posted and
// raises `done`; core0 pushes the sound of the frames done and raises
// `pushed`. core0 posts frame k at the end of its own work on it (about 10 ms
// into the frame) and pushes frame k-1 at the start of frame k+2 (SOUND_AHEAD
// frames posted): core1 has nearly two frames for each frame, while it also
// serves the display's interrupts, so core0 never has to wait for it. A slot
// is only written by core1 between its post and its sound being done, and by
// core0 otherwise. One slot more than that: the sound pushed last is still
// read until the next push (pumpSound()).
// ---------------------------------------------------------------------------
#define SOUND_AHEAD 3
#define SOUND_SLOTS (SOUND_AHEAD + 1)
static bool soundOnCore1 = false;
// the slots' events and sound in PSRAM, as pico-namcos1 (core1 reads a
// frame's events and writes its sound once)
#define AUDIO_FRAME_BYTES (2 * SAMPLES_PER_FRAME * sizeof(int16_t))
static s18_event_t *core1Events[SOUND_SLOTS];
static int core1Nevents[SOUND_SLOTS];
static uint32_t core1Frame[SOUND_SLOTS]; // the core's number of each slot's frame
static int16_t *core1Audio[SOUND_SLOTS];
static volatile uint32_t soundPosted = 0, soundDone = 0;
static uint32_t soundPushed = 0; // core0's own

#if S18_FRAME_STATS
static void statsStartCounter();
#endif

static void __not_in_flash_func(soundTask)()
{
#if S18_FRAME_STATS
    static bool counting = false; // the cycle counter is per core
    if (!counting)
    {
        statsStartCounter();
        counting = true;
    }
#endif
    const uint32_t done = soundDone;
    if (done == soundPosted)
        return;
    __dmb();
    const int slot = done % SOUND_SLOTS;
#if S18_NO_SOUND_TEST
    // measuring: no sound board, to see what it costs core0 through the
    // shared XIP cache
    memset(core1Audio[slot], 0, AUDIO_FRAME_BYTES);
#else
#if S18_FRAME_STATS
    const uint32_t s0 = time_us_32();
#endif
    s18_sound_frame(core1Frame[slot], core1Events[slot], core1Nevents[slot], core1Audio[slot], SAMPLES_PER_FRAME);
#if S18_FRAME_STATS
    if (time_us_32() - s0 > soundMaxUs)
        soundMaxUs = time_us_32() - s0;
#endif
#endif
    __dmb();
    soundDone = done + 1;
}

// Waits until core1 has made the sound of frames up to `frames`. A core1 that
// does not answer (it should within a frame) makes the sound go back to core0.
static void __not_in_flash_func(waitSoundDone)(uint32_t frames)
{
    const uint64_t t0 = Frens::time_us();
    while ((int32_t)(soundDone - frames) < 0)
    {
        if (Frens::time_us() - t0 > 100000)
        {
            printf("Sound on core1 does not answer: on core0 from now on\n");
            video_output_set_background_task(nullptr);
            soundOnCore1 = false;
            soundDone = soundPosted;
            break;
        }
        tight_loop_contents();
    }
    __dmb();
}

// core1 idle, nothing pending: before the sound board is reset or set up,
// and around the settings menu. The sound not pushed yet is dropped.
static void waitSound()
{
    if (!soundOnCore1)
        return;
    waitSoundDone(soundPosted);
    soundPushed = soundPosted;
#if FRENS_HDMI
    hdmiRestN = 0;
#endif
}

static void __not_in_flash_func(postSound)(uint32_t frame, const s18_event_t *events, int n)
{
    if (soundPosted - soundPushed >= SOUND_AHEAD)
    {
        // the slot is still taken (not pushed yet): drop that frame's sound
        waitSoundDone(soundPushed + 1);
        soundPushed++;
#if FRENS_HDMI
        hdmiRestN = 0; // it may have been in this slot
#endif
    }
    const int slot = soundPosted % SOUND_SLOTS;
    s18_event_t *dst = core1Events[slot];
    for (int i = 0; i < n; i++)
        dst[i] = events[i];
    core1Nevents[slot] = n;
    core1Frame[slot] = frame;
    __dmb();
    soundPosted = soundPosted + 1;
}

// The sound to push at the start of a frame: two frames before the one posted
// last, or nothing when there is none yet.
static const int16_t *__not_in_flash_func(core1SoundToPush)()
{
    if (soundPosted - soundPushed < SOUND_AHEAD)
        return nullptr;
#if S18_FRAME_STATS
    const uint32_t w0 = time_us_32();
#endif
    waitSoundDone(soundPushed + 1);
#if S18_FRAME_STATS
    round_.pushWait = time_us_32() - w0;
#endif
    if (!soundOnCore1)
        return nullptr;
    const int16_t *audio = core1Audio[soundPushed % SOUND_SLOTS];
    soundPushed++;
    return audio;
}

// The sound of the frame just run: made here, or handed to core1.
static void __not_in_flash_func(makeSound)()
{
    const s18_event_t *events;
    uint32_t frame;
    const int n = s18_take_events(&events, &frame);
    if (soundOnCore1)
    {
        postSound(frame, events, n);
        return;
    }
    s18_sound_frame(frame, events, n, audioBuf, SAMPLES_PER_FRAME);
    audioPending = true;
}

// At the start of a frame: the sound of an earlier frame to the audio sinks.
static void __not_in_flash_func(pushFrameSound)()
{
    if (soundOnCore1)
    {
        const int16_t *audio = core1SoundToPush();
        if (audio)
            pushAudio(audio, SAMPLES_PER_FRAME, true);
        return;
    }
    if (audioPending)
    {
        pushAudio(audioBuf, SAMPLES_PER_FRAME, false); // the next frame's is made in the same place
        audioPending = false;
    }
}

// ---------------------------------------------------------------------------
// Video: draw the picture from the machine's RAM as it is, plus the FPS
// digits. Called right after the frame pace returns, i.e. at the start of
// output VBLANK, before the next frame of the main CPU runs, so the
// single-buffered framebuffer is rewritten ahead of scan-out, band by band.
// The sprites and colours were prepared (s18_render_begin) at the end of the
// frame before, and an earlier frame's sound is pushed after the second band:
// nothing comes between the pace and the first rows, which the display
// reaches about 1.6 ms after the pace (the picture starts 8 rows down), and
// the push (1.15 ms for the HDMI audio packets) comes where the bands drawn
// are about a band ahead of the display. The borders above and below the
// picture are painted only when they need it.
// ---------------------------------------------------------------------------
static bool fpsShown = false;
static bool skipDraw = false; // the last frame ran late: this one is not drawn

#if S18_FRAME_STATS
#include "hardware/structs/m33.h"
#include "hardware/clocks.h"

// s18_internal.h's profiling: cycles per part of a frame, from the DWT cycle
// counter
extern "C" uint32_t s18_prof[17]; // S18_NPROF (s18/s18_internal.h)

// Musashi's instruction hook (S18_M68K_PROFILE): the 68000's instructions,
// for the frame with the longest run
static uint32_t m68kInsns = 0;
extern "C" void __not_in_flash_func(s18_m68k_profile_hook)(unsigned int pc)
{
    (void)pc;
    m68kInsns++;
}
extern "C" uint32_t s18_m68k_spins;
extern "C" uint32_t __not_in_flash_func(s18_cycles)(void)
{
    return m33_hw->dwt_cyccnt;
}

static void statsStartCounter()
{
    m33_hw->demcr |= M33_DEMCR_TRCENA_BITS;
    m33_hw->dwt_ctrl |= M33_DWT_CTRL_CYCCNTENA_BITS;
}

// A window of 300 game frames. Its frame rates are measured against the
// clock: the game frames run, the pictures drawn and the frames the display
// showed, from the time the window took. The printout itself blocks core0 for
// about 30 ms (stdio on the UART); the pacing is set back on the display
// afterwards, so it does not show as a late frame in the next window.
static struct
{
    uint32_t frames, emu_sum, emu_max, draw_sum, draw_max;
    uint32_t idle_sum, idle_min, late, skipped; // paceFrame(): the wait for the display
    uint32_t behind;                           // of the late frames: in the right display frame, too late to draw
    uint32_t torn;                             // bands the display came by while they were drawn
    uint32_t after;                            // pictures drawn behind the display
    uint32_t late_max;                         // the latest start of a frame after its display frame's
    uint32_t run_max, post_max, begin_max, push_max; // the parts' longest, us
    uint32_t m68k_max, mcu_max, slow_max;            // of run_max's parts in one frame, us
    uint32_t max_insns, max_spins, med_insns;        // the 68000's instructions and spins skipped in its longest frame
    uint32_t dropped;                          // display frames the game did not run (lagging more than a frame)
    uint64_t t0;                               // the window's start
    uint32_t disp0;                            // the display's frame counter then
    uint32_t underruns0;                       // the HDMI audio underruns then
} stats = {0, 0, 0, 0, 0, 0, UINT32_MAX, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static void paceFrame(bool init);
static inline uint32_t displayFrameCounter();

static void statsWindowStart()
{
    memset(&stats, 0, sizeof(stats));
    stats.idle_min = UINT32_MAX;
    stats.t0 = Frens::time_us();
    stats.disp0 = displayFrameCounter();
    stats.underruns0 = hstx_di_queue_get_underrun_count();
}

// x frames in us microseconds, as frames a second with two decimals
static void printRate(const char *what, uint32_t x, uint64_t us)
{
    const uint32_t r = us ? (uint32_t)(((uint64_t)x * 100000000ull + us / 2) / us) : 0;
    printf("%s %lu.%02lu", what, (unsigned long)(r / 100), (unsigned long)(r % 100));
}

// The last window's numbers, for the frame rate line on screen (the serial
// console is not always there): emulation, drawing and the sound board
// (core1) per frame, and the least time left, in tenths of ms.
static char statsLine[40];

static void statsAdd(uint32_t emu, uint32_t draw)
{
    if (stats.t0 == 0)
        statsWindowStart();
    stats.emu_sum += emu;
    stats.draw_sum += draw;
    if (emu > stats.emu_max)
        stats.emu_max = emu;
    if (draw > stats.draw_max)
        stats.draw_max = draw;
    if (stats.frames == 20) // the hold-up of the last printout is over: from here on gaps are the game's
        stats.underruns0 = hstx_di_queue_get_underrun_count();
    if (++stats.frames == 300)
    {
        const uint64_t us = Frens::time_us() - stats.t0;
        const uint32_t underrunsEnd = hstx_di_queue_get_underrun_count();
        const uint32_t disp = displayFrameCounter() - stats.disp0;
        printRate("frame rate: game", stats.frames, us);
        printRate(", drawn", stats.frames - stats.skipped, us);
        printRate(", display", disp, us);
        printf(" fps; %lu display frames dropped (%lu frames in %lu ms)\n", (unsigned long)stats.dropped,
               (unsigned long)stats.frames, (unsigned long)(us / 1000));
        printf("frame stats: emulate %lu us (max %lu), draw %lu us (max %lu)\n",
               (unsigned long)(stats.emu_sum / stats.frames), (unsigned long)stats.emu_max,
               (unsigned long)(stats.draw_sum / stats.frames), (unsigned long)stats.draw_max);
        const uint32_t mhz = clock_get_hz(clk_sys) / 1000000;
        printf("  max us: 68000+8751 %lu (68000 %lu, of it slow bus %lu; 8751 %lu), sound hand-off %lu, "
               "sprite set-up %lu, sound push %lu; the 68000's longest frame: %lu instructions, %lu spins skipped "
               "(a frame in the middle of the window: %lu)\n",
               (unsigned long)stats.run_max, (unsigned long)stats.m68k_max, (unsigned long)stats.slow_max,
               (unsigned long)stats.mcu_max, (unsigned long)stats.post_max, (unsigned long)stats.begin_max,
               (unsigned long)stats.push_max, (unsigned long)stats.max_insns, (unsigned long)stats.max_spins,
               (unsigned long)stats.med_insns);
        printf("  idle us: avg %lu min %lu, late frames %lu (%lu of them less than a frame), frames not drawn %lu, "
               "bands torn %lu, pictures behind the display %lu, latest start %lu us\n",
               (unsigned long)(stats.idle_sum / stats.frames), (unsigned long)stats.idle_min,
               (unsigned long)stats.late, (unsigned long)stats.behind, (unsigned long)stats.skipped,
               (unsigned long)stats.torn, (unsigned long)stats.after, (unsigned long)stats.late_max);
        printf("  parts us: 68000+8751 %lu (8751 %lu), sound board %lu (YM3438s %lu, RF5C68 %lu, Z80 %lu, YM writes %lu, "
               "mix %lu), draw %lu (tilemaps %lu: fg %lu bg %lu text %lu; sprites %lu; VDP %lu)\n",
               (unsigned long)(s18_prof[0] / mhz / stats.frames), (unsigned long)(s18_prof[7] / mhz / stats.frames),
               (unsigned long)(s18_prof[1] / mhz / stats.frames),
               (unsigned long)(s18_prof[2] / mhz / stats.frames), (unsigned long)(s18_prof[3] / mhz / stats.frames),
               (unsigned long)(s18_prof[14] / mhz / stats.frames), (unsigned long)(s18_prof[16] / mhz / stats.frames),
               (unsigned long)(s18_prof[15] / mhz / stats.frames),
               (unsigned long)(s18_prof[4] / mhz / stats.frames), (unsigned long)(s18_prof[5] / mhz / stats.frames),
               (unsigned long)(s18_prof[8] / mhz / stats.frames), (unsigned long)(s18_prof[9] / mhz / stats.frames),
               (unsigned long)(s18_prof[10] / mhz / stats.frames), (unsigned long)(s18_prof[6] / mhz / stats.frames),
               (unsigned long)(s18_prof[13] / mhz / stats.frames));
        {
            const uint32_t e = stats.emu_sum / stats.frames / 100, d = stats.draw_sum / stats.frames / 100;
            const uint32_t i = stats.idle_min / 100, so = s18_prof[1] / mhz / stats.frames / 100;
            const uint32_t t = s18_prof[5] / mhz / stats.frames / 100, p = s18_prof[6] / mhz / stats.frames / 100;
            snprintf(statsLine, sizeof(statsLine), "e%lu.%lu d%lu.%lu t%lu.%lu p%lu.%lu i%lu.%lu s%lu.%lu",
                     (unsigned long)(e / 10), (unsigned long)(e % 10), (unsigned long)(d / 10),
                     (unsigned long)(d % 10), (unsigned long)(t / 10), (unsigned long)(t % 10),
                     (unsigned long)(p / 10), (unsigned long)(p % 10), (unsigned long)(i / 10),
                     (unsigned long)(i % 10), (unsigned long)(so / 10), (unsigned long)(so % 10));
        }
        printf("  longest round: %lu us at frame %lu: wait for the sound %lu, 68000+8751 %lu, sound hand-off %lu, sprite "
               "set-up %lu, draw %lu (sound push %lu, of it waiting %lu; guard %lu); %lu rounds over a display frame; "
               "guard %lu us a frame; core1's longest sound %lu us\n",
               (unsigned long)worstRound.total, (unsigned long)worstRound.frame, (unsigned long)worstRound.wait,
               (unsigned long)worstRound.run, (unsigned long)worstRound.post, (unsigned long)worstRound.begin,
               (unsigned long)worstRound.draw, (unsigned long)worstRound.push, (unsigned long)worstRound.pushWait,
               (unsigned long)worstRound.guard, (unsigned long)over, (unsigned long)(guardSum / stats.frames),
               (unsigned long)soundMaxUs);
        memset(&worstRound, 0, sizeof(worstRound));
        over = guardSum = soundMaxUs = 0;
        memset(s18_prof, 0, sizeof(s18_prof));
        const s18_stats_t *st = s18_stats();
        printf("  machine: pc %06lx/%04lx, sprites %lu, latch writes %lu, sound events max %lu, spins %lu/%lu, "
               "audio rms %lu\n",
               (unsigned long)st->main_pc, (unsigned long)st->sound_pc, (unsigned long)st->sprites_drawn,
               (unsigned long)st->latch_writes, (unsigned long)st->max_events, (unsigned long)st->m68k_spins,
               (unsigned long)st->z80_spins,
               (unsigned long)(audioN ? (uint32_t)__builtin_sqrt((double)audioSq / audioN) : 0));
        // The HDMI audio: packets the display wanted when the queue was empty
        // (heard as a gap), counted over the window but for its start (the
        // printout itself holds core0 for about two frames, which the display
        // then misses), and the queue's level at a push
        printf("  hdmi audio: %lu underruns, queue at a push min %lu max %lu\n",
               (unsigned long)(underrunsEnd - stats.underruns0), (unsigned long)diLevelMin,
               (unsigned long)diLevelMax);
        diLevelMin = UINT32_MAX;
        diLevelMax = 0;
        audioSq = 0;
        audioN = 0;
        paceFrame(true); // the printout took ~30 ms: not the game's lateness
        statsWindowStart();
        roundStart = 0; // nor the longest round
    }
}
#endif

static uint32_t lastDrawUs = 0;

// Where the display is. The frame counter advances at the start of the
// vertical sync (480p: line 10 of 525); the picture's row y is sent
// 2 + 33 + 2 * (PIC_Y + y) lines later, and read from the canvas a line before
// that. A frame that had to wait for the counter knows that moment exactly
// (frameStartUs); the frames after it are DISPLAY_FRAME_US apart (800 x 525
// pixels at 25.2 MHz: 60 Hz).
#define DISPLAY_FRAME_US 16667u
#define DISPLAY_LINE_NS ((DISPLAY_FRAME_US * 1000u) / 525u)
static inline uint32_t rowSentUs(int y) // after the frame's start
{
    return ((uint32_t)(2 + 33 + 2 * (PIC_Y + y)) * DISPLAY_LINE_NS) / 1000u;
}
static uint32_t frameStartUs = 0; // the start of the display frame being drawn

// When a picture is drawn. The canvas is also what the display sends, and a
// band of rows takes a while, layer by layer: if the display comes by in the
// meantime, its rows show half drawn, as dark lines. So the bands are drawn
// either all ahead of the display, from the start of its frame, or, when that
// would fail at one of them, all behind it: then each waits until the display
// has sent it, and the picture is seen in the next display frame, whole.
// Behind the display a picture may also start late, which leaves time for
// slow ones: up to DRAW_LATE_MAX_US, the sound that comes late with it being
// covered by the audio cushions. Beyond that a picture is left out.
//
// This goes for the picture as it is (S18_VIEW_RASTER). The bands of a turned
// one cross the display's way in any case: they are drawn aside, and only
// when to start matters. The LCD back-end reads the canvas at moments of its
// own: there a picture starts with its frame or is left out.
#if FRENS_LCD
#define DRAW_LATE_MAX_US 500u
#else
#define DRAW_LATE_MAX_US 9000u
#endif
#define DRAW_BANDS (S18_H / DRAW_BAND)
static uint32_t bandUs[DRAW_BANDS]; // how long the last picture's bands took
static uint32_t pushUs = 1200;      // and the push of a frame's sound
static uint32_t drawEndUs = 0;      // when presentFrame() was done
static uint32_t restUs = 0;         // from there to the next frame's pace: the emulation

static inline uint32_t sinceFrameStart()
{
    return time_us_32() - frameStartUs;
}

// Whether a picture started t us into the display frame stays ahead of it.
static bool __not_in_flash_func(staysAhead)(uint32_t t)
{
    for (int b = 0; b < DRAW_BANDS; b++)
    {
        if (b == 2)
            t += pushUs;
        if (t + bandUs[b] + bandUs[b] / 4 + 100 > rowSentUs(b * DRAW_BAND))
            return false;
        t += bandUs[b];
    }
    return true;
}

// When a picture started t us into the display frame would be done, behind
// the display (or crossing its way).
static uint32_t __not_in_flash_func(doneBehind)(uint32_t t, bool raster)
{
    t += pushUs;
    for (int b = 0; b < DRAW_BANDS; b++)
    {
        const uint32_t sent = rowSentUs((b + 1) * DRAW_BAND);
        if (raster && t < sent)
            t = sent;
        t += bandUs[b];
    }
    return t;
}

// The picture on the canvas (see presentFrame).
static int picX = 0, picY = PIC_Y, picW = S18_W, picH = S18_H;

// The canvas around the picture.
static void paintBorders()
{
    for (int y = 0; y < fbHeight; y++)
    {
        uint16_t *dst = fbLine(y);
        const bool in = y >= picY && y < picY + picH;
        for (int x = 0; x < fbWidth; x++)
            if (!in || x < picX || x >= picX + picW)
                dst[x] = 0;
    }
}

// The frame rate and the HSTX auto-resyncs since boot, in the border above
// the picture (one row of text): "60 R0" ("R" and a digit, "R+" from 10 on;
// the serial log gives the exact total with each resync). An upright picture
// fills the tall canvas from top to bottom: there the characters stand below
// each other in the border at the left, which is one character wide. Over the
// picture the next one would be drawn across them before the display is there.
static_assert((TALL_W - S18_H) / 2 >= FONT_CHAR_WIDTH, "the overlay must fit beside an upright picture");
static void drawFps()
{
    const uint16_t white = rgb(255, 255, 255), black = rgb(0, 0, 0);
    char s[6] = {(char)('0' + (fps / 10) % 10), (char)('0' + fps % 10), 0};
#if FRENS_HDMI // the LCD (FRENS_LCD) has no resyncs
    const int n = get_video_output_resync_count();
    s[2] = ' ';
    s[3] = 'R';
    s[4] = (char)(n < 10 ? '0' + n : '+');
#endif
    if (fbHeight > SCREENHEIGHT)
    {
        for (int i = 0; s[i]; i++)
        {
            const char c[2] = {s[i], 0};
            overlayText(0, i, c, white, black);
        }
    }
    else
    {
        overlayText(1, 0, s, white, black);
    }
#if S18_FRAME_STATS
    // the measuring build: the last window's times (statsAdd)
    overlayText(7, 0, statsLine, rgb(255, 255, 0), black);
#endif
}

static void __noinline __not_in_flash_func(presentFrame)()
{
    if (state != State::Game)
    {
        pushFrameSound(); // the silence of the menus
        return;
    }
    const uint64_t t0 = Frens::time_us();
    const bool showFps = settings.flags.displayFrameRate;

    const s18_view_t view = currentView();
    const bool upright = view == S18_VIEW_UPRIGHT;
    if (setTallCanvas(upright))
        bordersValid = false;
    picW = upright ? S18_H : S18_W;
    picH = upright ? S18_W : S18_H;
    picX = (fbWidth - picW) / 2;
    picY = (fbHeight - picH) / 2;
    if (!bordersValid || (fpsShown && !showFps))
    {
        paintBorders();
        bordersValid = true;
        skipDraw = false;
        s18_guard_reset(); // the canvas does not hold the game's last picture
    }
    fpsShown = showFps;

    if (!skipDraw)
    {
        // In bands of rows, ahead of the display or behind it (see "When a
        // picture is drawn"). An earlier frame's sound goes first, or ahead
        // of the display after the second band. (An upright picture's bands
        // are columns of it, which the display crosses: what moves can show
        // a slanted edge there, a frame's movement wide.)
        const bool guard = s18_guard_on();
        const bool aside = FRENS_LCD || view != S18_VIEW_RASTER || (guard && s18_guard_soft());
        uint16_t *const pic = fbLine(picY) + picX;
        const bool raster = !FRENS_LCD && view == S18_VIEW_RASTER;
        bool behind = raster && !staysAhead(sinceFrameStart());
        const int pushAt = behind ? 0 : 2 * DRAW_BAND;
        for (int y = 0; y < S18_H; y += DRAW_BAND)
        {
            if (y == pushAt)
            {
                const uint32_t p0 = time_us_32();
                pushFrameSound();
                pushUs = time_us_32() - p0;
#if S18_FRAME_STATS
                round_.push = pushUs;
                if (pushUs > stats.push_max)
                    stats.push_max = pushUs;
#endif
            }
            else
            {
                pumpSound();
            }
            uint32_t &took = bandUs[y / DRAW_BAND];
            if (raster)
            {
                // slower than the last picture: from here on behind as well
                if (!behind && sinceFrameStart() + took + 100 > rowSentUs(y))
                    behind = true;
                while (behind && sinceFrameStart() < rowSentUs(y + DRAW_BAND))
                    tight_loop_contents();
            }
            const uint32_t b0 = sinceFrameStart();
            if (aside)
            {
                for (int b = y; b < y + DRAW_BAND; b += S18_BAND)
                {
                    s18_render_rows(bandBuf, S18_W, b, b + S18_BAND);
#if S18_FRAME_STATS
                    const uint32_t g0 = time_us_32();
#endif
                    s18_show_band(pic, fbWidth, view, bandBuf, b, guard);
#if S18_FRAME_STATS
                    round_.guard += time_us_32() - g0;
#endif
                }
            }
            else
            {
                s18_render_rows(pic + y * fbWidth, fbWidth, y, y + DRAW_BAND);
#if S18_FRAME_STATS
                const uint32_t g0 = time_us_32();
#endif
                for (int b = y; guard && b < y + DRAW_BAND; b += S18_BAND)
                    s18_guard_look(pic + b * fbWidth, fbWidth, b);
#if S18_FRAME_STATS
                round_.guard += time_us_32() - g0;
#endif
            }
            const uint32_t b1 = sinceFrameStart();
            took = b1 - b0;
#if S18_FRAME_STATS
            // the display came by: in this frame or in the next
            const uint32_t from = rowSentUs(y), to = rowSentUs(y + DRAW_BAND);
            if (raster && ((b0 < to && b1 > from) || b1 > DISPLAY_FRAME_US + from))
                stats.torn++;
#endif
        }
#if S18_FRAME_STATS
        if (behind)
            stats.after++;
#endif
    }
    else
    {
        pushFrameSound();
#if S18_FRAME_STATS
        stats.skipped++;
#endif
    }
    if (showFps)
        drawFps();
    lastDrawUs = (uint32_t)(Frens::time_us() - t0);
    drawEndUs = time_us_32();
#if S18_FRAME_STATS
    round_.draw = lastDrawUs;
    guardSum += round_.guard;
#endif
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

// One GPIO port's pad in io::GamePadState button bits; see pico-outrun's
// nespadGameBits() for why the pad type is read as "SNES or not".
static uint32_t nespadGameBits(uint16_t n, uint8_t type)
{
    typedef io::GamePadState::Button B;
    uint32_t b = 0;
    if (n & (1u << 2)) b |= B::SELECT;
    if (n & (1u << 3)) b |= B::START;
    if (n & (1u << 4)) b |= B::UP;
    if (n & (1u << 5)) b |= B::DOWN;
    if (n & (1u << 6)) b |= B::LEFT;
    if (n & (1u << 7)) b |= B::RIGHT;
    if (type != NESPAD_TYPE_SNES)
    {
        if (n & (1u << 0)) b |= B::A;
        if (n & (1u << 1)) b |= B::B;
    }
    else
    {
        if (n & (1u << 0)) b |= B::B;
        if (n & (1u << 1)) b |= B::Y;
        if (n & (1u << 8)) b |= B::A;
        if (n & (1u << 9)) b |= B::X;
    }
    return b;
}

// io::GamePadState buttons to s18_input.h's pad bits.
static uint32_t padBits(uint32_t b)
{
    typedef io::GamePadState::Button B;
    uint32_t p = 0;
    if (b & B::A) p |= S18_PAD_A;
    if (b & B::B) p |= S18_PAD_B;
    if (b & B::X) p |= S18_PAD_X;
    if (b & B::Y) p |= S18_PAD_Y;
    if (b & B::SELECT) p |= S18_PAD_SELECT;
    if (b & B::START) p |= S18_PAD_START;
    if (b & B::UP) p |= S18_PAD_UP;
    if (b & B::DOWN) p |= S18_PAD_DOWN;
    if (b & B::LEFT) p |= S18_PAD_LEFT;
    if (b & B::RIGHT) p |= S18_PAD_RIGHT;
    return p;
}

// The two players' controllers: *p1 and *p2 the pads' own buttons (coin,
// start, the menu), *g1 and *g2 by role, which the game plays (s18_pads_roles():
// the Button Layout setting applies to the pads with four face buttons).
// Player 1: the first USB pad, the first GPIO pad and the Wii pad; player 2:
// the second USB pad and the second GPIO pad.
static void readPads(uint16_t wii, uint32_t *p1, uint32_t *p2, uint32_t *g1, uint32_t *g2)
{
    typedef io::GamePadState::Button B;
    const int snesLayout = settings.flags.snesButtonLayout;
    uint32_t a = 0, b = 0, ga = 0, gb = 0;
    // One pad: its buttons, and the same by role.
    auto add = [snesLayout](uint32_t &p, uint32_t &g, uint32_t buttons, bool fourFaceButtons) {
        const uint32_t bits = padBits(buttons);
        p |= bits;
        g |= s18_pads_roles(bits, snesLayout && fourFaceButtons);
    };
    auto &gp = io::getCurrentGamePadState(0);
    if (gp.connected)
        add(a, ga, gp.buttons, gp.snesFaceButtons);
    auto &gp2 = io::getCurrentGamePadState(1);
    if (gp2.connected)
        add(b, gb, gp2.buttons, gp2.snesFaceButtons);
#if NES_PIN_CLK != -1
    add(a, ga, nespadGameBits(nespad_states_ext[0], nespad_padtype[0]), nespad_padtype[0] == NESPAD_TYPE_SNES);
#endif
#if NES_PIN_CLK_1 != -1
    add(b, gb, nespadGameBits(nespad_states_ext[1], nespad_padtype[1]), nespad_padtype[1] == NESPAD_TYPE_SNES);
#endif
    uint32_t w = 0;
    if (wii & (1u << 0)) w |= B::A;
    if (wii & (1u << 1)) w |= B::B;
    if (wii & (1u << 2)) w |= B::SELECT;
    if (wii & (1u << 3)) w |= B::START;
    if (wii & (1u << 4)) w |= B::UP;
    if (wii & (1u << 5)) w |= B::DOWN;
    if (wii & (1u << 6)) w |= B::LEFT;
    if (wii & (1u << 7)) w |= B::RIGHT;
    if (wii & (1u << 8)) w |= B::X;
    if (wii & (1u << 9)) w |= B::Y;
    add(a, ga, w, true); // the Wii Classic controller has four, as pico-infonesPlus takes it
    *p1 = a;
    *p2 = b;
    *g1 = ga;
    *g2 = gb;
}

// ---------------------------------------------------------------------------
// Wii Classic controller (I2C): started here before the game and retried
// about once a second while no pad answers. From pico-mooncresta.
// ---------------------------------------------------------------------------
#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
static void wiipadPoll()
{
    static int frames = 0;
    if (wiipad_is_connected() || ++frames < 60)
        return;
    frames = 0;
    wiipad_begin();
}
#endif

// ---------------------------------------------------------------------------
// Frame pacing: one game frame per displayed frame, from the display's frame
// counter (see pico-galagino's main.cpp). A frame that overruns a displayed
// frame is caught up by starting the next one at once, so no sound is lost.
// Its picture is drawn late if there is time for it (see "When a picture is
// drawn") and left out otherwise, which gives the time back. One more than a
// frame behind, the missed frames are dropped.
// ---------------------------------------------------------------------------
static inline uint32_t displayFrameCounter()
{
    return hstx_getframecounter();
}

static void paceFrame(bool init)
{
    static uint32_t target = 0;
    static uint32_t syncCount = 0, syncUs = 0; // the last display frame start seen as it happened
    static bool synced = false;
    if (init)
    {
        target = displayFrameCounter();
        skipDraw = false;
        synced = false;
        return;
    }
    pumpSound();
    restUs = time_us_32() - drawEndUs;
    target++;
    const int32_t lag = (int32_t)(displayFrameCounter() - target);
#if S18_FRAME_STATS
    const uint64_t w0 = Frens::time_us();
#endif
    skipDraw = false;
    if (lag < 0)
    {
        while ((int32_t)(displayFrameCounter() - target) < 0)
            __compiler_memory_barrier(); // the counter is advanced by core1
        frameStartUs = syncUs = time_us_32();
        syncCount = target;
        synced = true;
    }
    else if (lag > 0)
    {
        target = displayFrameCounter();
        skipDraw = true;
        synced = false;
#if S18_FRAME_STATS
        stats.late++;
        stats.dropped += (uint32_t)lag; // display frames without a game frame of their own
#endif
    }
    else
    {
        // The display frame this one was meant for has begun.
        frameStartUs = syncUs + (target - syncCount) * DISPLAY_FRAME_US;
        const uint32_t late = sinceFrameStart();
#if FRENS_LCD
        skipDraw = !synced || late > DRAW_LATE_MAX_US;
#else
        const bool raster = currentView() == S18_VIEW_RASTER;
        skipDraw = !synced || (!(raster && staysAhead(late)) &&
                               doneBehind(late, raster) + restUs > DISPLAY_FRAME_US + DRAW_LATE_MAX_US);
#endif
#if S18_FRAME_STATS
        stats.late++;
        stats.behind++;
        if (late > stats.late_max)
            stats.late_max = late;
#endif
    }
#if S18_FRAME_STATS
    const uint32_t idle = (uint32_t)(Frens::time_us() - w0);
    stats.idle_sum += idle;
    if (idle < stats.idle_min)
        stats.idle_min = idle;
#endif
}

// ---------------------------------------------------------------------------
// Once per frame
// ---------------------------------------------------------------------------
#if S18_TOUR
static int tourSet = S18_SET_ASTORM - 1;

static void tourNext()
{
    do
        tourSet = (tourSet + 1) % S18_SET_COUNT;
    while (available[tourSet] < 0);
    waitSound();
    audioPending = false;
    printf("Tour: %s\n", s18_sets[tourSet].title);
    startSet(tourSet);
    bordersValid = false;
    paceFrame(true);
    statsWindowStart();
}
#endif

static void processPerFrame()
{
#if S18_FRAME_STATS
    if (state == State::Game && roundStart)
    {
        round_.total = time_us_32() - roundStart;
        round_.frame = gameFrame;
        if (round_.total > DISPLAY_FRAME_US)
            over++;
        if (round_.total > worstRound.total)
            worstRound = round_;
    }
    memset(&round_, 0, sizeof(round_));
#endif
    paceFrame(false);
#if S18_FRAME_STATS
    roundStart = time_us_32();
#endif
#if S18_TOUR
    if (navailable > 0 && (state != State::Game || gameFrame >= TOUR_FRAMES))
    {
        tourNext();
        roundStart = 0;
        return;
    }
    tourSet = running;
#endif

    presentFrame(); // and, after its second band, the sound of an earlier frame
    if (state == State::Chooser)
        carouselRender(carousel); // ahead of the scan-out

    Frens::pollHeadPhoneJack();

#if ENABLE_VU_METER
    // Fruit Jam Button 2 toggles the VU meter, as in the sibling emulators.
    if (isVUMeterToggleButtonPressed())
    {
        settings.flags.enableVUMeter = !settings.flags.enableVUMeter;
        FrensSettings::savesettings();
        turnOffAllLeds();
    }
#endif

    nespad_read_start();
    Frens::blinkLed((displayFrameCounter() >> 5) & 1);
    nespad_read_finish();

    tuh_task();
    uint16_t wii = 0;
#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    wiipadPoll();
    wii = wiipad_read(); // boards without the Wii port do not link wiipad at all
#endif

    uint32_t p1 = 0, p2 = 0, g1 = 0, g2 = 0;
    readPads(wii, &p1, &p2, &g1, &g2);
    int settingsCombo = 0, fpsToggle = 0;
    const uint32_t in = s18_pads_map(&pads, p1, p2, g1, g2, settings.flags.rapidFireOnB, &settingsCombo, &fpsToggle);
    if (fpsToggle)
        settings.flags.displayFrameRate = !settings.flags.displayFrameRate;
    // Outside a game SELECT pressed and let go alone, a coin in a game, opens
    // the settings menu too: as in the other emulators' lists
    if (settingsCombo || (state != State::Game && (in & (S18_IN_COIN1 | S18_IN_COIN2))))
        showSettings = true;

    if (showSettings)
    {
        showSettings = false;
        waitSound(); // core1 idle: Reset Game resets the sound board from here
        audioPending = false;
        g_settings_visibility = state != State::Game ? visibilityList
                                : navailable > 1     ? visibilityQuit
                                                     : visibilityOnly;
        menuCanvas(); // the settings menu draws on the 320x240 canvas
        int rval = showSettingsMenu(true);

        // menu.cpp saves only down the SAVE path; `settings` only ever holds
        // committed values, so writing again can never persist a cancelled edit.
        FrensSettings::savesettings();
        scaleMode8_7_ = Frens::applyScreenMode(settings.screenMode);
        Frens::setVolume(settings.volumeLevel);

        // Without a set there is nothing to return to. Reboot, so a set just
        // copied onto the card in USB drive mode is picked up.
        if (state == State::NoSets)
        {
            printf("Rebooting to look for the ROM sets again...\n");
            watchdog_reboot(0, 0, 0);
            while (true)
                tight_loop_contents();
        }
        if (state == State::Game)
        {
            const bool newDips = dipsChanged, resetDips = dipsReset;
            dipsChanged = dipsReset = false;
            if (newDips)
                s18_set_dips(dipPorts);
            if (rval == 3 && navailable > 1) // Quit game: back to the set menu
                enterChooser();
            else if (rval == 5 || resetDips) // Reset Game, or a DIP switch changed
            {
                s18_reset();
                s18_sound_reset();
                s18_render_begin();
            }
        }
        else if (state == State::Chooser)
        {
            carouselRedraw();
        }
        else if (state == State::Failed)
        {
            enterSets();
        }
        s18_pads_reset(&pads);
        bordersValid = false; // the menu drew over the whole screen
        paceFrame(true);
        lastFrameUs = Frens::time_us();
        return;
    }

    switch (state)
    {
    case State::Game:
    {
        const uint64_t t0 = Frens::time_us();
#if S18_FRAME_STATS
        const uint32_t q11 = s18_prof[11], q12 = s18_prof[12], q7 = s18_prof[7];
        const uint32_t spins0 = s18_m68k_spins;
        m68kInsns = 0;
#endif
        // The sound board's replies of the frame S18_REPLY_DELAY before go into
        // this one: that frame's sound must be made (presentFrame's push has
        // normally waited for it already).
        if (soundOnCore1)
            waitSoundDone(soundPosted - (S18_REPLY_DELAY - 1));
#if S18_FRAME_STATS
        round_.wait = (uint32_t)(Frens::time_us() - t0);
        gameFrame++;
#endif
#if S18_AUTOPLAY
        // stats builds only: as the host harness's --coin 2600 --start 2700
        // --play 2800 (--coin 3900 ... in a tour), from the game's start, to
        // measure play on the board with no one at the controls
        const uint32_t coin = S18_TOUR ? TOUR_ATTRACT : 2600;
        uint32_t ain = in;
        {
            const uint32_t f = gameFrame - 1;
            if (f >= coin && f < coin + 6)
                ain |= S18_IN_COIN1;
            if (f >= coin + 100 && f < coin + 106)
                ain |= S18_IN_START1;
            if (f >= coin + 200)
            {
                static const uint32_t dirs[8] = {S18_IN_RIGHT, S18_IN_RIGHT, S18_IN_RIGHT | S18_IN_UP, S18_IN_RIGHT,
                                                 S18_IN_LEFT,  S18_IN_DOWN,  S18_IN_RIGHT,            S18_IN_UP};
                const uint32_t q = f - (coin + 200);
                if ((q & 7) < 3)
                    ain |= S18_IN_B1;
                if ((q % 90) < 6)
                    ain |= S18_IN_B2;
                ain |= dirs[(q / 40) & 7];
            }
        }
        s18_run_frame(ain);
#else
        s18_run_frame(in);
#endif
#if S18_FRAME_STATS
        const uint32_t ta = time_us_32();
        {
            const uint32_t mhz = clock_get_hz(clk_sys) / 1000000;
            const uint32_t c68 = (s18_prof[11] - q11) / mhz, cs = (s18_prof[12] - q12) / mhz,
                           c51 = (s18_prof[7] - q7) / mhz;
            if (c68 > stats.m68k_max)
            {
                stats.m68k_max = c68;
                stats.max_insns = m68kInsns;
                stats.max_spins = s18_m68k_spins - spins0;
            }
            if (stats.frames == 150)
                stats.med_insns = m68kInsns;
            if (cs > stats.slow_max)
                stats.slow_max = cs;
            if (c51 > stats.mcu_max)
                stats.mcu_max = c51;
        }
#endif
        makeSound();
#if S18_FRAME_STATS
        const uint32_t tb = time_us_32();
#endif
        s18_render_begin(); // the next draw's sprites and colours, from this frame
#if S18_FRAME_STATS
        {
            const uint32_t tc = time_us_32(), run = ta - (uint32_t)t0, post = tb - ta, begin = tc - tb;
            round_.run = run - round_.wait;
            round_.post = post;
            round_.begin = begin;
            if (run > stats.run_max)
                stats.run_max = run;
            if (post > stats.post_max)
                stats.post_max = post;
            if (begin > stats.begin_max)
                stats.begin_max = begin;
        }
        statsAdd((uint32_t)(Frens::time_us() - t0), lastDrawUs);
#else
        (void)t0;
#endif
        break;
    }
    case State::Chooser:
    {
        // silence: pushed as audioBuf, core1 making nothing
        memset(audioBuf, 0, sizeof(audioBuf));
        if (!soundOnCore1)
            audioPending = true;
        const int set = carouselFrame(carousel, carouselButtons(p1));
        if (set >= 0)
        {
            startSet(set);
            bordersValid = false;
            paceFrame(true);
        }
        break;
    }
    case State::Failed:
#if FRENS_ATTRACT_APP
        // Attract mode: the reason on screen for a few seconds, then the
        // loader's next application
        {
            static int attractFailedFrames = 0;
            if (Frens::attractActive() && ++attractFailedFrames >= 5 * 60)
                Frens::attractNext();
        }
#endif
        if (p1 & S18_PAD_START)
        {
            enterSets();
            bordersValid = false;
        }
        else
            ArcadeUi::settingsLine();
        break;
    case State::NoSets:
#if FRENS_ATTRACT_APP
        if (Frens::attractActive())
            Frens::attractNext(); // nothing to show
#endif
        ArcadeUi::settingsLine(NO_SETS_MORE);
        break;
    }

    if (settings.flags.displayFrameRate)
    {
        uint64_t now = Frens::time_us();
        uint64_t dt = now - lastFrameUs;
        lastFrameUs = now;
        if (dt > 0)
            fps = (uint32_t)((1000000 + dt / 2) / dt);
    }
}

int main()
{
    // The clock is fixed (see S18_CLOCKFREQ_KHZ): with the two limits equal
    // there is nothing to choose; initAll() reconciles the setting with
    // FlashParams.
    Frens::setOverclockLimits(S18_CLOCKFREQ_KHZ, S18_CLOCKFREQ_KHZ, S18_VOLTAGE, S18_VOLTAGE);
    Frens::setClocksAndStartStdio(S18_CLOCKFREQ_KHZ, S18_VOLTAGE);

    printf("==========================================================================================\n");
    printf("picoSystem18 %s\n", SWVERSION);
    printf("Build date: %s %s\n", __DATE__, __TIME__);
    printf("HW_CONFIG=%d  HSTX=%d  CPU freq: %lu kHz\n", HW_CONFIG, HSTX, (unsigned long)(clock_get_hz(clk_sys) / 1000));
    printf("==========================================================================================\n");

#if S18_FRAME_STATS
    statsStartCounter();
#endif
    FrensSettings::initSettings(FrensSettings::ARCADE);
    s18_init(S18_FMT_RGB555, SAMPLERATE);

    // No ROM is ever selected through the browser; the sets are read below.
    char dummyRom[FF_MAX_LFN];
    dummyRom[0] = 0;
    clearRestartMark();
    sdOk = Frens::initAll(dummyRom, S18_CLOCKFREQ_KHZ, 0, 0, AUDIOBUFFERSIZE, false, true);

    if (sdOk)
    {
        // loadsettings() inside initAll resets every setting when
        // settings.currentDir does not exist. There is no ROM browser to
        // create it, so make it (FR_EXIST later on is fine) and load again.
        f_mkdir("/roms");
        f_mkdir(ROMROOT);
        for (int s = 0; s < S18_SET_COUNT; s++)
        {
            char dir[48];
            setDir(s, dir, sizeof(dir));
            f_mkdir(dir);
        }
        FrensSettings::loadsettings();
    }
    // All arcade games share /settings_ARC.dat and with it currentDir. Keep it
    // at /roms/arcade, which every arcade game creates.
    strcpy(settings.currentDir, ROMROOT);
    g_settings_visibility = visibilityList;
    g_available_screen_modes = g_available_screen_modes_ct;
    if (!g_available_screen_modes[static_cast<int>(settings.screenMode)])
        settings.screenMode = ScreenMode::NOSCANLINE_1_1;
    scaleMode8_7_ = Frens::applyScreenMode(settings.screenMode);
    // The saved volume, on the DAC or the PWM output (initAll() sets it as well).
    Frens::setVolume(settings.volumeLevel);

#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    // after initAll(), so after the DAC: see wiipadPoll()
    if (!wiipad_is_connected())
        wiipad_begin();
#endif

    video_output_set_background_task(soundTask);
    soundOnCore1 = true;
    printf("Sound board on core1\n");

    printf("PSRAM: %s\n", Frens::isPsramEnabled() ? "yes" : "no: the game cannot run");
    // the frames' sound slots, in PSRAM (core1 writes a frame's 3 KB once)
    for (int i = 0; i < SOUND_SLOTS && Frens::isPsramEnabled(); i++)
    {
        core1Events[i] = (s18_event_t *)psramAlloc(S18_MAX_EVENTS * sizeof(s18_event_t));
        core1Audio[i] = (int16_t *)psramAlloc(AUDIO_FRAME_BYTES);
        if (!core1Events[i] || !core1Audio[i])
            soundOnCore1 = false; // no PSRAM to spare: no game will start either
    }
    // the memory the board keeps for good: the sound board's RAM and the
    // YM3438s' hot tables in the arena, the rest in PSRAM
    if (Frens::isPsramEnabled() && !s18_alloc(fastAlloc, psramAlloc))
        printf("No memory for the board\n");
    arenaKept = arenaUsed;
    printf("SRAM arena: %lu of %lu bytes kept\n", (unsigned long)arenaKept, (unsigned long)sizeof(arena));
    openFlashPart();
    probeSets();
    // started again after copying a set's data into flash: that set at once
    const int restartSet = takeRestartStart();
    if (restartSet >= 0 && available[restartSet] >= 0)
        startSet(restartSet);
    else
    {
        if (restartSet < 0)
            fromSplash = ArcadeUi::splash();
        enterSets();
    }

    paceFrame(true);
    lastFrameUs = Frens::time_us();
    while (true)
        processPerFrame();
}
