/* history, participants, word wrap */
#include "../../crowpanel_diag/tests/testfw.h"
#include "core/chatlog.h"
#include "core/roster.h"

static int w1(uint32_t cp) { return cp == 0x4E00 ? 2 : 1; }

static void history(void)
{
    static chatlog_t c;
    chat_init(&c);
    CHECK(chat_first(&c) == 0 && chat_get(&c, 0) == NULL);
    for (int i = 1; i <= CHAT_MAX + 10; i++) {
        chat_msg_t *m = chat_add(&c);
        snprintf(m->text, sizeof(m->text), "%d", i);
    }
    CHECK(c.last == CHAT_MAX + 10 && chat_first(&c) == 11);
    CHECK(chat_get(&c, 10) == NULL && atoi(chat_get(&c, 11)->text) == 11);
    CHECK(atoi(chat_get(&c, c.last)->text) == CHAT_MAX + 10 && chat_get(&c, c.last + 1) == NULL);
    uint32_t g = c.gen;
    chat_set_status(&c, 5, CS_READ, 0); /* already gone: ignored */
    CHECK(c.gen == g);
    chat_set_status(&c, 20, CS_READ, 0);
    CHECK(c.gen == g + 1 && chat_get(&c, 20)->status == CS_READ);
    chat_msg_t m;
    chat_set_text(&m, "a\x01\xFF\nї", 6);
    CHECK(!strcmp(m.text, "a ? ї"));
    char big[300];
    memset(big, 0, sizeof(big));
    for (int i = 0; i < 140; i++) memcpy(big + 2 * i, "ї", 2);
    chat_set_text(&m, big + 1 - 1, 280);
    CHECK_EQ_INT(strlen(m.text), MBP_TEXT_MAX);
    chat_set_text(&m, "x", 1);
    memmove(big + 1, big, 280);
    big[0] = 'x';
    chat_set_text(&m, big, 281);
    CHECK_EQ_INT(strlen(m.text), MBP_TEXT_MAX - 1); /* no half of a letter at the end */
}

static void wrap(void)
{
    uint16_t s[8];
    CHECK(text_wrap("", 10, w1, s, 8) == 1);
    CHECK(text_wrap("hello world", 20, w1, s, 8) == 1);
    CHECK(text_wrap("hello world", 8, w1, s, 8) == 2 && s[1] == 6);
    CHECK(text_wrap("hello world", 5, w1, s, 8) == 2 && s[1] == 6);
    CHECK(text_wrap("abcdefghij", 4, w1, s, 8) == 3 && s[1] == 4 && s[2] == 8);
    CHECK(text_wrap("aa bbbbbbbb", 4, w1, s, 8) == 3 && s[1] == 3 && s[2] == 7);
    CHECK(text_wrap("їїїї її", 4, w1, s, 8) == 2 && s[1] == 9);
    CHECK(text_wrap("aaaaaaaaaaaaaaaa", 1, w1, s, 8) == 8); /* bounded */
    const char *t = "Це довге повідомлення українською мовою, яке займає кілька рядків на екрані";
    int n = text_wrap(t, 20, w1, s, 8);
    CHECK(n >= 4);
    for (int i = 1; i < n; i++) CHECK(t[s[i] - 1] == ' ' && s[i] > s[i - 1]);
}

static void participants(void)
{
    static roster_t r;
    uint8_t idx[ROSTER_MAX];
    char l[40];
    roster_init(&r);
    roster_known(&r, 0x11, "Radio name", 100);
    peer_t *p = roster_touch(&r, 0x22, 1000);
    p->meshboy = true;
    roster_set_nick(&r, p, "Тарас");
    roster_touch(&r, 0x33, 2000);
    CHECK(roster_sorted(&r, idx) == 3);
    CHECK(r.p[idx[0]].node == 0x33 && r.p[idx[1]].node == 0x22 && r.p[idx[2]].node == 0x11);
    roster_known(&r, 0x22, "Other", 900); /* a Meshboy nickname wins over the radio's list */
    CHECK(!strcmp(roster_find(&r, 0x22)->nick, "Тарас"));
    roster_label(&r, 0x22, l, sizeof(l));
    CHECK(!strcmp(l, "Тарас"));
    p = roster_touch(&r, 0xABCD1234, 3000);
    roster_set_nick(&r, p, "Тарас");
    roster_label(&r, 0xABCD1234, l, sizeof(l));
    CHECK(!strcmp(l, "Тарас#1234")); /* same nickname: told apart by node */
    roster_label(&r, 0x77, l, sizeof(l));
    CHECK(!strcmp(l, "!00000077"));
    for (uint32_t i = 0; i < 40; i++) roster_touch(&r, 0x1000 + i, 10000 + i);
    CHECK(r.n == ROSTER_MAX && roster_find(&r, 0x11) == NULL && roster_find(&r, 0x22) == NULL);
    CHECK(roster_find(&r, 0x1000 + 39) != NULL);
    roster_known(&r, 0x99, "silent", 5000); /* may not push out people who wrote */
    CHECK(roster_find(&r, 0x99) == NULL);
    roster_init(&r); /* silent nodes: those the radio heard last stay */
    for (uint32_t i = 0; i < 60; i++) roster_known(&r, 0x2000 + i, "n", i == 3 ? 1000 : i);
    CHECK(roster_find(&r, 0x2003) && roster_find(&r, 0x2000 + 59) && !roster_find(&r, 0x2004));
    roster_sorted(&r, idx);
    CHECK(r.p[idx[0]].node == 0x2003);
}

void suite_chat(void);
void suite_chat(void)
{
    RUN(history);
    RUN(wrap);
    RUN(participants);
}
