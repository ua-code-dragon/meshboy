/* chat delivery between two devices over the simulated channel */
#include "unit.h"

static bool both_ready(void) { return mtc_ready(&unit(0)->c.mt) && mtc_ready(&unit(1)->c.mt); }
static bool idle(void) { return !comm_queued(&unit(0)->c) && !comm_queued(&unit(1)->c); }
static chat_msg_t *last(int i) { return chat_get(&unit(i)->c.chat, unit(i)->c.chat.last); }

static void clean_channel(void)
{
    unit_reset(2, 0, 0, 10);
    CHECK(run_until(both_ready, 5000));
    comm_t *a = &unit(0)->c, *b = &unit(1)->c;
    uint32_t s = comm_chat(a, MTC_BROADCAST, "Привіт усім!", g_now);
    CHECK(s && chat_get(&a->chat, s)->status == CS_QUEUED);
    CHECK(run_until(idle, 60000));
    CHECK(chat_get(&a->chat, s)->status == CS_HEARD);
    CHECK(unit(1)->chats == 1 && !strcmp(last(1)->text, "Привіт усім!") && !last(1)->direct &&
          !strcmp(last(1)->nick, "Оленка") && last(1)->node == NODE[0]);
    /* the sender is now a participant and can be answered directly */
    peer_t *p = roster_find(&b->peers, NODE[0]);
    CHECK(p && p->meshboy && p->heard && p->msgs == 1 && p->snr_x4 == 24 && p->rssi == -71);
    s = comm_chat(b, NODE[0], "Привіт, Оленко", g_now);
    CHECK(run_until(idle, 60000));
    CHECK(chat_get(&b->chat, s)->status == CS_READ && last(0)->direct && !strcmp(last(0)->nick, "Тарас"));
    CHECK(b->tx_repeats == 0 && a->rx_repeats == 0);
    CHECK(comm_chat(a, NODE[1], "", g_now) == 0);
    char big[MBP_TEXT_MAX + 2];
    memset(big, 'a', sizeof(big));
    big[MBP_TEXT_MAX + 1] = 0;
    CHECK(comm_chat(a, NODE[1], big, g_now) == 0);
    big[MBP_TEXT_MAX] = 0;
    CHECK(comm_chat(a, NODE[1], big, g_now) != 0);
    CHECK(run_until(idle, 60000) && strlen(last(1)->text) == MBP_TEXT_MAX);
    CHECK(unit(0)->radio.overflow == 0); /* the longest frame fits the radio's buffer */
    /* a full queue is reported */
    int n = 0;
    while (comm_chat(a, NODE[1], "x", g_now)) n++;
    CHECK(n == COMM_OUTQ);
    CHECK(run_until(idle, 600000) && unit(1)->chats == 2 + COMM_OUTQ);
}

static void lossy_channel(void)
{
    int delivered = 0, failed = 0, seen = 0, total = 120;
    unit_reset(2, 25, 30, 11);
    run_until(both_ready, 5000);
    for (int i = 0; i < total; i++) {
        char t[16];
        int from = i & 1;
        snprintf(t, sizeof(t), "msg %d", i);
        int before = unit(!from)->chats;
        uint32_t s = comm_chat(&unit(from)->c, NODE[!from], t, g_now);
        CHECK(run_until(idle, 400000));
        run_ms(6000); /* late repeats */
        int got = unit(!from)->chats - before;
        CHECK(got <= 1); /* never shown twice */
        seen += got;
        chat_msg_t *m = chat_get(&unit(from)->c.chat, s);
        /* "at the other radio" is said only when the message did arrive there */
        if (m->status == CS_HEARD) CHECK(m->err == MT_ERR_TIMEOUT && got == 1);
        else CHECK(m->status == CS_READ || m->status == CS_FAILED);
        if (m->status == CS_READ) { delivered++; CHECK(got == 1 && !strcmp(last(!from)->text, t)); }
        else failed++;
    }
    printf("  25%% loss, 30%% repeats: %d confirmed, %d reported as failed, %d arrived, of %d\n",
           delivered, failed, seen, total);
    CHECK(delivered >= total * 9 / 10);
}

/* A lost confirmation must not hold up a game for long */
static void lost_confirmation(void)
{
    for (int lose = 0; lose < 3; lose++) {
        unit_reset(2, 0, 0, 40);
        run_until(both_ready, 5000);
        run_ms(2000);
        g_air.drop_confirm = lose;
        uint32_t t = g_now, s = comm_chat(&unit(0)->c, NODE[1], "x", g_now);
        CHECK(run_until(idle, 200000));
        CHECK(chat_get(&unit(0)->c.chat, s)->status == CS_READ && unit(1)->chats == 1);
        CHECK(g_now - t < 8000u + 21000u * (uint32_t)lose);
        printf("  %d confirmations lost: done after %.1f s\n", lose, (g_now - t) / 1000.0);
    }
}

/* Bench finding: confirmations sent right behind the radio's own receipt were
 * missed, three times in a row, and the chat said "not delivered". */
static void answers_not_too_early(void)
{
    unit_reset(2, 0, 0, 41);
    run_until(both_ready, 5000);
    run_ms(2000);
    g_air.close_loss = true;
    uint32_t worst = 0;
    for (int i = 0; i < 20; i++) {
        uint32_t t = g_now, s = comm_chat(&unit(i & 1)->c, NODE[!(i & 1)], "x", g_now);
        CHECK(run_until(idle, 200000));
        CHECK(chat_get(&unit(i & 1)->c.chat, s)->status == CS_READ);
        if (g_now - t > worst) worst = g_now - t;
    }
    CHECK(worst < 10000 && unit(0)->c.tx_repeats + unit(1)->c.tx_repeats == 0);
    printf("  20 messages, slowest confirmed after %.1f s\n", worst / 1000.0);
}

/* The recipient's radio has the message, its Meshboy never answers */
static void radio_only(void)
{
    unit_reset(2, 0, 0, 42);
    run_until(both_ready, 5000);
    run_ms(2000);
    g_air.drop_confirm = 100;
    uint32_t s = comm_chat(&unit(0)->c, NODE[1], "x", g_now);
    CHECK(run_until(idle, 300000));
    chat_msg_t *m = chat_get(&unit(0)->c.chat, s);
    CHECK(m->status == CS_HEARD && m->err == MT_ERR_TIMEOUT && unit(1)->chats == 1);
}

static void special_cases(void)
{
    unit_reset(3, 0, 0, 12);
    run_until(both_ready, 5000);
    run_ms(2000);
    comm_t *a = &unit(0)->c;
    /* the radios do not know each other's key: the channel is used instead */
    g_air.pki_unknown = true;
    uint32_t s = comm_chat(a, NODE[1], "таємно", g_now);
    CHECK(run_until(idle, 120000));
    run_ms(5000);
    CHECK(chat_get(&a->chat, s)->status == CS_READ && unit(1)->chats == 1 && last(1)->direct);
    CHECK(unit(2)->chats == 0); /* everyone's radio hears it, only the recipient shows it */
    g_air.pki_unknown = false;
    /* airtime limit: waits, then goes out */
    g_air.duty_limit = true;
    s = comm_chat(a, NODE[1], "later", g_now);
    run_ms(150000);
    CHECK(chat_get(&a->chat, s)->status == CS_QUEUED && chat_get(&a->chat, s)->err == MT_ERR_DUTY_CYCLE);
    g_air.duty_limit = false;
    CHECK(run_until(idle, 120000) && chat_get(&a->chat, s)->status == CS_READ);
    /* nobody there */
    fr_power(&unit(1)->radio, false);
    s = comm_chat(a, NODE[1], "?", g_now);
    run_ms(300000);
    CHECK(chat_get(&a->chat, s)->status == CS_FAILED && chat_get(&a->chat, s)->err != 0);
    fr_power(&unit(1)->radio, true);
    /* link down while writing: the message waits for the radio */
    fr_power(&unit(0)->radio, false);
    run_ms(70000);
    s = comm_chat(a, NODE[1], "waits", g_now);
    run_ms(60000);
    CHECK(chat_get(&a->chat, s)->status == CS_QUEUED);
    fr_power(&unit(0)->radio, true);
    run_ms(90000);
    CHECK(chat_get(&a->chat, s)->status == CS_READ);
    /* an ordinary Meshtastic text is shown and marked */
    fr_inject(&unit(0)->radio, 0xAABBCCDD, MTC_BROADCAST, 1, (const uint8_t *)"test message", 12);
    CHECK(last(0)->plain && !strcmp(last(0)->text, "test message") && !strcmp(last(0)->nick, "!aabbccdd"));
    /* other private applications are ignored */
    int n = unit(0)->chats;
    fr_inject(&unit(0)->radio, 0xAABBCCDD, MTC_BROADCAST, 256, (const uint8_t *)"other app", 9);
    CHECK(unit(0)->chats == n && a->rx_foreign == 1);
}

static void hello_and_clock(void)
{
    unit_reset(3, 0, 0, 13);
    run_until(both_ready, 5000);
    run_ms(2000);
    comm_t *a = &unit(0)->c;
    CHECK(comm_hello(a, true, g_now) && !comm_hello(a, true, g_now)); /* rate limit */
    run_ms(30000);
    for (int i = 1; i < 3; i++) {
        peer_t *p = roster_find(&a->peers, NODE[i]);
        CHECK(p && p->meshboy && (p->games & 1));
    }
    CHECK(comm_unix(a, g_now) == 0);
    g_air.unix_time = 1797800000u;
    comm_chat(&unit(1)->c, MTC_BROADCAST, "hi", g_now);
    run_ms(10000);
    uint32_t want = g_air.unix_time + g_now / 1000u;
    CHECK(comm_unix(a, g_now) >= want - 1 && comm_unix(a, g_now) <= want + 1);
    run_ms(4000000); /* more than an hour later */
    want += 4000;
    CHECK(comm_unix(a, g_now) >= want - 2 && comm_unix(a, g_now) <= want + 2);
    comm_set_clock(a, 1800000000u, CLK_MANUAL, g_now);
    comm_set_clock(a, 1900000000u, CLK_PEER, g_now); /* a better source is not replaced */
    CHECK(comm_unix(a, g_now) == 1800000000u);
}

void suite_comm(void);
void suite_comm(void)
{
    RUN(clean_channel);
    RUN(lossy_channel);
    RUN(lost_confirmation);
    RUN(answers_not_too_early);
    RUN(radio_only);
    RUN(special_cases);
    RUN(hello_and_clock);
}
