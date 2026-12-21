#include "splash.h"
#include "board.h"
#include "build_info.h"
#include "config.h"
#include "gfx/gfx.h"
#include "gfx/images.h"
#include "hal/sysinfo.h"
#include "lang/lang.h"
#include "page_adkey.h"
#include "touch_input.h"

#define COL_X 10
#define COL_W 280                       /* text column: 35 characters */
/* mascot right-aligned, vertically centred; any size up to IMG_SPLASH_MAX_* */
#define ART_X (LCD_W - (int)img_mascot_splash.w - 4)
#define ART_Y ((LCD_H - (int)img_mascot_splash.h) / 2)
#define Y_COUNTDOWN 282
#define Y_HOLDING 300

void splash_draw(void)
{
    const sysinfo_t *si = sysinfo_get();
    lcd_fill_screen(C_BG);
    gfx_image(&img_mascot_splash, ART_X, ART_Y, CFG_SPLASH_SCANLINE_PCT);

    gfx_text(COL_X, 12, FW_NAME, C_FG, C_BG, 2, 0);
    gfx_text(COL_X, 48, "v" FW_VERSION "  CrowPanel Pico 3.5\"", C_FG, C_BG, 1, COL_W);
    gfx_text(COL_X, 66, BUILD_ID, C_DIM, C_BG, 1, COL_W);
    gfx_hline(COL_X, 88, COL_W, C_DIM);

    gfx_textf(COL_X, 96, C_DIM, C_BG, 1, COL_W, TXT_SPLASH_BOOT, (unsigned long)si->boot_count);
    gfx_textf(COL_X + 16, 114, C_FG, C_BG, 1, COL_W - 16, "%s", sysinfo_reset_cause_text());
    gfx_text(COL_X, 136, TXT_SPLASH_TOUCH, C_DIM, C_BG, 1, COL_W);
    gfx_text(COL_X + 16, 154, tin_cal_state_text(), C_FG, C_BG, 1, COL_W - 16);
    gfx_text(COL_X, 176, "AD KEY:", C_DIM, C_BG, 1, COL_W);
    gfx_text(COL_X + 16, 194, adk_rt_cal_state_text(), C_FG, C_BG, 1, COL_W - 16);
    if (si->prev_soak_interrupted) {
        gfx_text(COL_X, 214, TXT_SPLASH_SOAK, C_RED, C_BG, 1, COL_W);
    }
    gfx_hline(COL_X, 236, COL_W, C_DIM);
    gfx_text(COL_X, 244, TXT_SPLASH_RECOVERY1, C_ACCENT, C_BG, 1, COL_W);
    gfx_text(COL_X, 262, TXT_SPLASH_RECOVERY2, C_ACCENT, C_BG, 1, COL_W);
}

void splash_countdown(uint32_t left_ms)
{
    gfx_textf(COL_X, Y_COUNTDOWN, C_DIM, C_BG, 1, COL_W, TXT_SPLASH_COUNTDOWN,
              (unsigned long)(left_ms / 1000u), (unsigned long)((left_ms % 1000u) / 100u));
}

void splash_holding(uint32_t held_ms, uint16_t z)
{
    gfx_textf(COL_X, Y_HOLDING, C_ACCENT, C_BG, 1, COL_W, TXT_SPLASH_HOLDING,
              (unsigned long)held_ms, z);
}
