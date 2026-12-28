/* Side panel of the board games, see gpanel.h. Moved from page_checkers.c. */
#include "gpanel.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "core/ckai.h"
#include "lang/mb_lang.h"
#include "mb.h"

static ui_btn_t s_btns[5];         /* first the one in the header */
static int s_nb, s_py;
static bool s_ask_leave;

static ui_btn_t board_btn(void)
{
    return (ui_btn_t){{196, 3, 66, 24}, g_set.board_dark ? TXT_CK_BOARD_DARK : TXT_CK_BOARD_LIGHT, GPB_BOARD};
}

void gpanel_header(const char *title)
{
    ui_btn_t b = board_btn();
    mb_header(title);
    ui_draw_btn(&b, false);
}

void gpanel_begin(void)
{
    lcd_fill_rect(GPANEL_X, GPANEL_Y, GPANEL_W, LCD_H - GPANEL_Y, C_BG);
    s_py = GPANEL_Y;
    s_btns[0] = board_btn();
    s_nb = 1;
    ui_btn_reset();
}

void gpanel_btn(int id, const char *label, int slot)
{
    s_btns[s_nb++] = (ui_btn_t){{GPANEL_X, (int16_t)(LCD_H - 6 - 40 * (slot + 1)), GPANEL_W, 36}, label, id};
}

void gpanel_end(void)
{
    ui_draw_btns(s_btns + 1, s_nb - 1); /* the header draws the first */
}

int gpanel_event(const touch_ev_t *ev)
{
    return ui_btn_event(s_btns, s_nb, ev);
}

void gpanel_line(uint16_t c, const char *fmt, ...)
{
    static char t[192]; /* UTF-8 */
    uint16_t at[3];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(t, sizeof(t), fmt, ap);
    va_end(ap);
    int n = text_wrap(t, GPANEL_W / 8, mb_cell_w, at, 3);
    for (int i = 0; i < n; i++, s_py += 17) {
        static char part[96];
        size_t b = i + 1 < n ? at[i + 1] : strlen(t);
        snprintf(part, sizeof(part), "%.*s", (int)(b - at[i]), t + at[i]);
        gfx_text(GPANEL_X, s_py, part, c, C_BG, 1, GPANEL_W);
    }
    s_py += 3;
}

/* Screen texts; the USB console keeps ckai_level_name() */
const char *gpanel_level(int level)
{
    static const char *const k[] = {TXT_CK_LEVEL_EASY, TXT_CK_LEVEL_MEDIUM, TXT_CK_LEVEL_HARD};
    _Static_assert(sizeof(k) / sizeof(k[0]) == CKAI_LEVELS, "a label for every level");
    return level >= 0 && level < CKAI_LEVELS ? k[level] : "?";
}

const char *mb_reason_text(uint8_t reason)
{
    switch (reason) {
    case MBR_DECLINED: return TXT_CK_R_DECLINED;
    case MBR_BUSY: return TXT_CK_R_BUSY;
    case MBR_TAKEN: return TXT_CK_R_TAKEN;
    case MBR_UNSUPPORTED: return TXT_CK_R_UNSUPPORTED;
    case MBR_CANCELLED: return TXT_CK_R_CANCELLED;
    case MBR_RESIGN: return TXT_CK_R_RESIGN;
    case MBR_FINISHED: return TXT_CK_R_FINISHED;
    case MBR_DRAW: return TXT_CK_R_DRAW;
    case MBR_TIMEOUT: return TXT_CK_R_TIMEOUT;
    case MBR_DESYNC: return TXT_CK_R_DESYNC;
    case MBR_NO_SESSION: return TXT_CK_R_NO_SESSION;
    default: return TXT_CK_R_CLOSED;
    }
}

void gpanel_reset(void)
{
    s_ask_leave = false;
}

void gpanel_pair(const gpanel_pair_t *p)
{
    if (g_pair.peer == MTC_BROADCAST) {
        gpanel_line(C_FG, "%s", TXT_CK_WITH_ALL);
    } else {
        char n[40];
        roster_label(&g_comm.peers, g_pair.peer, n, sizeof(n));
        gpanel_line(C_FG, TXT_CK_WITH, n);
    }
    switch (g_pair.st) {
    case GP_INVITING:
        gpanel_line(C_ACCENT, "%s", TXT_CK_INVITED);
        gpanel_btn(GPB_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_SEATING:
        gpanel_line(C_ACCENT, "%s", TXT_CK_SEATING);
        gpanel_btn(GPB_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_CHOOSING:
        gpanel_line(C_ACCENT, "%s", TXT_CK_CHOOSE);
        gpanel_btn(GPB_COLOUR0, p->colour[0], 2);
        gpanel_btn(GPB_COLOUR1, p->colour[1], 1);
        gpanel_btn(GPB_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_WAIT_START:
        gpanel_line(C_ACCENT, "%s", TXT_CK_ACCEPTED);
        gpanel_btn(GPB_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_PLAYING:
        gpanel_line(C_DIM, "%s", p->you_play);
        if (g_pair.stalled) gpanel_line(C_RED, "%s", TXT_CK_NO_ANSWER);
        else if (g_pair.move_open) gpanel_line(C_FG, "%s", g_pair.retries ? TXT_CK_SENDING_AGAIN : TXT_CK_SENDING);
        else if (p->my_turn) gpanel_line(C_ACCENT, "%s", p->turn);
        else gpanel_line(C_FG, "%s", TXT_CK_WAITING);
        p->info();
        if (s_ask_leave) {
            gpanel_line(C_ORANGE, "%s", TXT_CK_ASK_GIVE_UP);
            gpanel_btn(GPB_LEAVE_YES, TXT_CK_YES_GIVE_UP, 1);
            gpanel_btn(GPB_LEAVE_NO, TXT_CK_NO_PLAY_ON, 0);
        } else {
            if (p->extra_id && p->my_turn && !g_pair.move_open) gpanel_btn(p->extra_id, p->extra, 2);
            gpanel_btn(GPB_SYNC, TXT_CK_SYNC, 1);
            gpanel_btn(GPB_LEAVE, TXT_CK_GIVE_UP, 0);
        }
        break;
    default:
        if (g_pair.reason == MBR_FINISHED) p->result();
        else if (g_pair.reason == MBR_RESIGN && g_pair.by_peer) gpanel_line(C_GREEN, "%s", TXT_CK_WIN_GAVE_UP);
        else if (g_pair.reason == MBR_RESIGN) gpanel_line(C_RED, "%s", TXT_CK_GAVE_UP);
        else gpanel_line(C_ORANGE, TXT_CK_GAME_OVER, mb_reason_text(g_pair.reason));
        if (p->board) p->info();
        if (g_pair.peer != MTC_BROADCAST && g_pair.peer) gpanel_btn(GPB_AGAIN, TXT_CK_PLAY_AGAIN, 1);
        gpanel_btn(GPB_CLOSE, TXT_CK_CLOSE, 0);
        break;
    }
}

gpanel_act_t gpanel_pair_touch(int id, uint8_t game)
{
    uint32_t ms = mb_ms();
    switch (id) {
    case GPB_BOARD: {
        g_set.board_dark = !g_set.board_dark;
        persist_status_t st = mb_save_board();
        if (st == PERSIST_OK) {
            ui_btn_t b = board_btn();
            if (!toast_active()) ui_draw_btn(&b, false);
        } else {
            toast(C_RED, TXT_CK_BOARD_NOT_SAVED, persist_status_text(st));
        }
        return GPA_ALL;
    }
    case GPB_SYNC: gp_sync(&g_pair); toast(C_FG, "%s", TXT_CK_ASKING); return GPA_NONE;
    case GPB_LEAVE: s_ask_leave = true; return GPA_PANEL;
    case GPB_LEAVE_NO: s_ask_leave = false; return GPA_PANEL;
    case GPB_LEAVE_YES: s_ask_leave = false; gp_leave(&g_pair, MBR_RESIGN, ms); return GPA_NONE;
    case GPB_COLOUR0: gp_start(&g_pair, 0, ms); return GPA_ALL;
    case GPB_COLOUR1: gp_start(&g_pair, 1, ms); return GPA_ALL;
    case GPB_CANCEL: gp_leave(&g_pair, MBR_CANCELLED, ms); gp_leave(&g_pair, 0, ms); ui_goto(&page_games); return GPA_LEFT;
    case GPB_CLOSE: gp_leave(&g_pair, 0, ms); ui_goto(&page_games); return GPA_LEFT;
    case GPB_AGAIN: {
        uint32_t peer = g_pair.peer;
        gp_leave(&g_pair, 0, ms);
        if (!gp_invite(&g_pair, peer, game, ms)) toast(C_ORANGE, "%s", TXT_CK_INVITE_FAILED);
        return GPA_ALL;
    }
    default: return GPA_NONE;
    }
}
