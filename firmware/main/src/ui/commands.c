#include "commands.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "config.h"
#include "hal/boot_guard.h"
#include "hal/buttons.h"
#include "hal/link_uart.h"
#include "mb.h"
#include "pico/stdlib.h"
#include "ui/page_adkey.h"

static struct { int x, y, step; uint64_t t; } s_tap;

void commands_help(void)
{
    printf("radio:    radio | apply | nick <name> | channel <name> | phrase <text> | psk <64 hex> | "
           "region <n> | save | time <unix>\n"
           "chat:     people | hello | chat <text> | dm <node hex> <text> | log\n"
           "games:    game | invite <node hex|all> [dots] | accept | start white|black|red|blue | sync | leave | "
           "autoplay on|off\n"
           "testing:  mode config|chat|games | tap <x> <y> | press a|b|mode|k1..k5 | keys | pins | uarttest [?] | boot | hangtest <step>\n");
}

bool commands_touch(uint64_t now, touch_ev_t *ev)
{
    if (!s_tap.step || now < s_tap.t) return false;
    memset(ev, 0, sizeof(*ev));
    ev->type = s_tap.step == 1 ? TE_DOWN : TE_UP;
    ev->x = (int16_t)s_tap.x;
    ev->y = (int16_t)s_tap.y;
    ev->t_us = now;
    s_tap.step = s_tap.step == 1 ? 2 : 0;
    s_tap.t = now + 80000u;
    return true;
}

static void cmd_radio(void)
{
    const mtc_t *m = &g_comm.mt;
    const mtc_radio_t *r = &m->r;
    char fp[9], fs[9];
    mtc_want_t w;
    mbs_fingerprint(r->psk, r->psk_len, fp);
    mbs_fingerprint(g_set.psk, 32, fs);
    mbs_want(&g_set, &w);
    printf("line: %s; state: %s; settings writer: %s\n", link_present() ? "up" : "silent",
           mtc_state_name(m->st), mtc_apply_name(m->apply));
    printf("radio: node %08lx \"%s\" (%s), firmware %s, region %lu, preset %lu, hops %lu, role %lu\n",
           (unsigned long)r->node, r->long_name, r->short_name, r->fw, (unsigned long)r->region,
           (unsigned long)r->preset, (unsigned long)r->hop_limit, (unsigned long)r->role);
    printf("channel: \"%s\", key %u bytes, check code %s%s\n", r->ch_name, r->psk_len, fp,
           !r->have_channel ? "" : mbs_key_is_standard(r->psk, r->psk_len) ? " (standard Meshboy key)"
           : mbs_key_public(r->psk, r->psk_len) ? " (Meshtastic factory key)" : " (own key)");
    printf("serial module: enabled %d, mode %lu, RX IO%lu, TX IO%lu, baud code %lu; managed %d, power saving %d\n",
           r->serial_enabled, (unsigned long)r->serial_mode, (unsigned long)r->serial_rxd,
           (unsigned long)r->serial_txd, (unsigned long)r->serial_baud, r->managed, r->power_saving);
    printf("here: nick \"%s\", channel \"%s\", region %u, preset %u, key %s; differs from the radio: %u\n",
           g_set.nick, g_set.ch_name, g_set.region, g_set.preset, g_set.key_mode ? fs : "as in the radio",
           mtc_ready(m) ? mtc_diff(m, &w) : 0u);
    const link_stats_t *l = link_stats();
    printf("uart: in %lu, out %lu, line errors %lu, overruns %lu, up %lu, down %lu\n",
           (unsigned long)l->rx_bytes, (unsigned long)l->tx_bytes, (unsigned long)l->line_errors,
           (unsigned long)l->rx_ring_full, (unsigned long)l->ups, (unsigned long)l->downs);
    printf("frames: in %lu, out %lu, damaged %lu, stray bytes %lu, connects %lu, lost %lu\n",
           (unsigned long)m->rx_frames, (unsigned long)m->tx_frames, (unsigned long)m->rx_bad,
           (unsigned long)m->rx_skipped, (unsigned long)m->syncs, (unsigned long)m->lost);
    printf("messages: in %lu, repeats %lu, out %lu, sent again %lu, failed %lu, waiting %d\n",
           (unsigned long)g_comm.rx_msgs, (unsigned long)g_comm.rx_repeats, (unsigned long)g_comm.tx_msgs,
           (unsigned long)g_comm.tx_repeats, (unsigned long)g_comm.tx_failed, comm_queued(&g_comm));
}

static void cmd_people(void)
{
    uint8_t idx[ROSTER_MAX];
    int n = roster_sorted(&g_comm.peers, idx);
    for (int i = 0; i < n; i++) {
        const peer_t *p = &g_comm.peers.p[idx[i]];
        printf("%08lx  %-20s %s msgs %u snr %d rssi %d hops %u\n", (unsigned long)p->node, p->nick,
               p->meshboy ? "meshboy" : p->heard ? "other  " : "silent ", p->msgs, p->snr_x4 / 4, p->rssi, p->hops);
    }
    printf("%d nodes\n", n);
}

static void cmd_log(void)
{
    static const char *const st[] = {"received", "waiting", "sent", "on the air", "confirmed", "FAILED"};
    for (uint32_t s = chat_first(&g_comm.chat); s && s <= g_comm.chat.last; s++) {
        const chat_msg_t *m = chat_get(&g_comm.chat, s);
        char t[6];
        mb_time_text(m->unix_s, t);
        printf("%lu %s %s%s [%s%s%s] %s\n", (unsigned long)s, t, m->out ? "me -> " : "",
               m->out && !m->direct ? "all" : m->nick, st[m->status > 5 ? 0 : m->status], m->err ? ": " : "",
               m->err ? mt_err_name(m->err) : "", m->text);
    }
}

static bool parse_node(const char *s, uint32_t *node)
{
    if (!strncmp(s, "all", 3)) {
        *node = MTC_BROADCAST;
        return true;
    }
    if (*s == '!') s++;
    char *e;
    *node = (uint32_t)strtoul(s, &e, 16);
    return e != s && *node != 0;
}

static bool hex_key(const char *s, uint8_t out[32])
{
    if (s[0] == '0' && s[1] == 'x') s += 2;
    if (strlen(s) != 64) return false;
    for (int i = 0; i < 32; i++) {
        char b[3] = {s[2 * i], s[2 * i + 1], 0}, *e;
        out[i] = (uint8_t)strtoul(b, &e, 16);
        if (*e) return false;
    }
    return true;
}

bool commands_exec(const char *c)
{
    uint32_t ms = mb_ms(), node;
    char word[12];
    size_t k = strcspn(c, " ");
    const char *arg = c[k] ? c + k + 1 : "";
    if (k >= sizeof(word)) return false;
    memcpy(word, c, k);
    word[k] = '\0';
#define IS(w) (strcmp(word, w) == 0)
    if (IS("radio")) cmd_radio();
    else if (IS("people")) cmd_people();
    else if (IS("log")) cmd_log();
    else if (IS("hello")) printf("%s\n", comm_hello(&g_comm, true, ms) ? "asked" : "too soon");
    else if (IS("chat")) printf("message %lu\n", (unsigned long)comm_chat(&g_comm, MTC_BROADCAST, arg, ms));
    else if (IS("dm")) {
        const char *t = strchr(arg, ' ');
        if (!t || !parse_node(arg, &node)) printf("usage: dm <node hex> <text>\n");
        else printf("message %lu\n", (unsigned long)comm_chat(&g_comm, node, t + 1, ms));
    } else if (IS("nick")) {
        if (mbp_nick_ok(arg)) {
            snprintf(g_set.nick, sizeof(g_set.nick), "%s", arg);
            g_set.nick_set = 1;
            comm_set_nick(&g_comm, arg);
            printf("nick \"%s\" (not saved)\n", g_set.nick);
        } else printf("not a valid nickname\n");
    } else if (IS("channel") && arg[0] && strlen(arg) < sizeof(g_set.ch_name)) {
        snprintf(g_set.ch_name, sizeof(g_set.ch_name), "%s", arg);
        printf("channel \"%s\" (not saved)\n", g_set.ch_name);
    } else if (IS("phrase") || IS("psk")) {
        char fp[9];
        if (IS("phrase")) mbs_key_from_passphrase(&g_set, arg);
        else if (hex_key(arg, g_set.psk)) g_set.key_mode = MBS_KEY_SET;
        else { printf("a key is 64 hex digits\n"); return true; }
        mbs_fingerprint(g_set.psk, 32, fp);
        printf("key set, check code %s%s (not saved)\n", fp, mbs_key_is_standard(g_set.psk, 32) ? " (standard)" : "");
    } else if (IS("region")) {
        g_set.region = (uint8_t)atoi(arg);
        printf("region %s (not saved)\n", mbs_name(mbs_regions, mbs_nregions, g_set.region));
    } else if (IS("save")) printf("%s\n", persist_status_name(mb_save_settings()));
    else if (IS("apply")) {
        mtc_want_t w;
        mbs_want(&g_set, &w);
        printf("%s\n", mtc_apply_name(mtc_apply_settings(&g_comm.mt, ms, &w)));
    } else if (IS("time")) {
        uint32_t t = (uint32_t)strtoul(arg, NULL, 10);
        comm_set_clock(&g_comm, t, CLK_MANUAL, ms);
        printf("clock %lu, radio: %s\n", (unsigned long)comm_unix(&g_comm, ms),
               t > 1700000000u && mtc_set_time(&g_comm.mt, ms, t) ? "set" : "not set");
    } else if (IS("game")) {
        bool dots = g_pair.r && g_pair.r->game == MBG_DOTS;
        printf("pair: %s %s, peer %08lx, move %u, colour %u, %s; result %s; invitations %d\n",
               g_pair.r ? g_pair.r->name : "-", gp_state_name(g_pair.st), (unsigned long)g_pair.peer, g_pair.ply,
               dots ? g_dt.my_colour : g_ck.my_colour,
               g_pair.st == GP_OVER ? mbp_reason_name(g_pair.reason) : g_pair.stalled ? "STALLED" : "ok",
               dots ? dt_result_name(g_dt.g.result) : ck_result_name(g_ck.g.result), gp_invites(&g_pair));
        printf("board %08lx%s; in flight: type %02x, own move open %d, retries %u, resyncs %u\n",
               (unsigned long)(dots ? dt_hash(&g_dt.g) : ck_hash(&g_ck.g.b)), dots ? " (dots)" : "",
               g_pair.tx ? g_pair.tx_type : 0, g_pair.move_open, g_pair.retries, g_pair.resyncs);
        if (dots) printf("dots: red %u, blue %u, free %u\n", g_dt.g.score[0], g_dt.g.score[1], g_dt.g.free);
        checkers_solo_info();
        dots_info();
        bricks_info();
        printf("boards: %s\n", g_set.board_dark ? "dark" : "light");
    } else if (IS("invite")) {
        uint8_t game = strstr(arg, "dots") ? MBG_DOTS : MBG_CHECKERS100;
        if (!parse_node(arg, &node)) printf("usage: invite <node hex|all> [dots]\n");
        else printf("%s\n", gp_invite(&g_pair, node, game, ms) ? "sent" : "not possible now");
    } else if (IS("accept")) {
        bool ok = false;
        for (int i = 0; i < GP_INVITES && !ok; i++) ok = gp_accept(&g_pair, i, ms);
        printf("%s\n", ok ? "accepted" : "no invitation, or busy");
    } else if (IS("start")) printf("%s\n", gp_start(&g_pair, arg[0] == 'b' ? CK_BLACK : CK_WHITE, ms) ? "ok" : "not now");
    else if (IS("boot")) {
        unsigned n;
        boot_step_t b = guard_last_stop(&n);
        extern volatile uint32_t g_usb_stale;
        printf("ignored USB completions: %lu; ", (unsigned long)g_usb_stale);
        if (b == BS_NONE) printf("the previous start did not hang\n");
        else {
            guard_place_t w = guard_place();
            printf("the previous start stopped at \"%s\", %u in a row; %s pc=%08lx lr=%08lx %lu core %u",
                   guard_step_name(b), n, w.kind == 'C' ? "CRASH" : w.kind == 'F' ? "FREEZE"
                   : w.kind == 'P' ? "PANIC" : "place unknown", w.pc, w.lr, w.psr, w.core);
            if (w.text) printf(" \"%.48s\"", w.text);
            printf("\n");
        }
    } else if (IS("hangtest")) {
        boot_step_t b = (boot_step_t)((unsigned)atoi(arg) % BS_COUNT);
        printf("restarting with a hang at \"%s\"\n", guard_step_name(b));
        sleep_ms(50);
        guard_test(b);
    } else if (IS("uarttest")) {
        if (strcmp(arg, "?")) link_test_internal();
        link_test_print();
    } else if (IS("sync")) printf("%s\n", gp_sync(&g_pair) ? "ok" : "no game");
    else if (IS("leave")) gp_leave(&g_pair, MBR_RESIGN, ms);
    else if (IS("autoplay")) {
        g_autoplay = strcmp(arg, "on") == 0;
        printf("autoplay %s\n", g_autoplay ? "on: this device accepts invitations and plays by itself" : "off");
    } else if (IS("mode")) {
        mode_open(arg[0] == 'g' ? MODE_GAMES : arg[0] == 'c' && arg[1] == 'h' ? MODE_CHAT : MODE_CONFIG);
        printf("page %s\n", ui_current()->title);
    } else if (IS("tap")) {
        if (sscanf(arg, "%d %d", &s_tap.x, &s_tap.y) == 2) {
            s_tap.step = 1;
            s_tap.t = 0;
        }
        printf("page %s\n", ui_current()->title);
    } else if (IS("keys")) {
        printf("keys:");
        for (int f = 0; f < KF_COUNT; f++) {
            int in = keys_map()->in[f];
            printf(" %s ", key_func_name(f));
            if (in > KI_AD_LAST) printf("%s;", in == KI_A ? "A" : "B");
            else printf("K%d;", in);
        }
        printf(" %s\n", keys_map_saved() ? "saved" : keymap_is_default(keys_map()) ? "default" : "not saved");
    } else if (IS("press")) {
        if ((arg[0] | 32) == 'k') {
            keys_simulate(arg[1] - '0');
            return true;
        }
        for (int i = 0; i < BTN_COUNT; i++)
            if ((arg[0] | 32) == (button_name((btn_id_t)i)[0] | 32)) button_simulate((btn_id_t)i);
    } else if (IS("pins")) {
        static const uint8_t k_free[] = CFG_FREE_PINS;
        static const char *const k_wire[] = {"open", "GND", "3V3"};
        for (int i = 0; i < BTN_COUNT; i++)
            printf("button %s, GP%u: %s, presses %lu\n", button_name((btn_id_t)i), button_pin((btn_id_t)i),
                   button_down((btn_id_t)i) ? "pressed" : "released", (unsigned long)button_presses((btn_id_t)i));
        for (unsigned i = 0; i < sizeof(k_free); i++)
            printf("GP%u: %s\n", k_free[i], k_wire[pin_probe(k_free[i])]);
    } else return false;
    return true;
}
