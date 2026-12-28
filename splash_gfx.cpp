// The splash screen of the graphical menu
#include "menu_gfx.h"
#if FRENS_GFX_MENU
#include "splash_picture.h"
#include "repo_code.h"

void splashPage(MenuGfx::Splash &page)
{
    static const MenuGfx::Credit credits[] = {
        {"Based on", "MAME, A. Giles, hap"},
        {nullptr, "D. Haywood, O. Galibert"},
        {"68000", "Karl Stenerud"},
        {"Z80, 8751", "J. Buchmueller, S. Ellenoff"},
        {nullptr, "M. Abadia"},
        {"YM3438", "J. Burczynski, T. Satoh"},
        {"Pico port", "@frenskefrens"},
        {"HDMI driver", "fliperama86"},
        {"NES/WII controllers", "@PaintYourDragon"},
        {nullptr, "@adafruit"},
    };
    page.picture = &splashPicture;
    page.clip = &splashPictureClip;
    page.title = "Pico-Sys18";
    page.subtitle = "System 18 arcade games";
    page.credits = credits;
    page.creditCount = sizeof(credits) / sizeof(credits[0]);
    page.link = "github.com/PicoPlus-devel/pico-system18";
    page.repo = &repoCode;
}
#endif
