/* Key map of the games and moving a cursor with the keys */
#include <string.h>
#include "../../crowpanel_diag/tests/testfw.h"
#include "core/keymap.h"
#include "core/nav.h"

static void default_keys(void)
{
    keymap_t m;
    keymap_default(&m);
    CHECK(keymap_valid(&m) && keymap_is_default(&m));
    CHECK(m.in[KF_LEFT] == 1 && m.in[KF_UP] == 2 && m.in[KF_DOWN] == 3 && m.in[KF_RIGHT] == 4 && m.in[KF_ENTER] == 5);
    CHECK(m.in[KF_FIRE] == KI_A && m.in[KF_BOMB] == KI_B);
    CHECK(keymap_func_of(&m, 5) == KF_ENTER && keymap_func_of(&m, KI_B) == KF_BOMB && keymap_func_of(&m, 0) == -1);
    CHECK(!strcmp(key_func_name(KF_ENTER), "ENTER") && !strcmp(key_func_name(KF_COUNT), "?"));
    keymap_t bad = m;
    bad.in[KF_UP] = 1; /* twice */
    CHECK(!keymap_valid(&bad));
    bad = m; bad.in[KF_BOMB] = 0;
    CHECK(!keymap_valid(&bad));
    bad.in[KF_BOMB] = KI_LAST + 1;
    CHECK(!keymap_valid(&bad));
}

static void assign_swaps(void)
{
    keymap_t m;
    keymap_default(&m);
    CHECK(keymap_assign(&m, KF_ENTER, KI_A)); /* an AD key and a button change places */
    CHECK(m.in[KF_ENTER] == KI_A && m.in[KF_FIRE] == 5 && keymap_valid(&m) && !keymap_is_default(&m));
    CHECK(keymap_assign(&m, KF_ENTER, KI_A) && m.in[KF_FIRE] == 5); /* no change */
    CHECK(!keymap_assign(&m, KF_COUNT, 1) && !keymap_assign(&m, -1, 1));
    CHECK(!keymap_assign(&m, KF_UP, 0) && !keymap_assign(&m, KF_UP, KI_LAST + 1));
    uint32_t r = 12345;
    for (int i = 0; i < 5000; i++) {
        r = r * 1664525u + 1013904223u;
        keymap_assign(&m, (int)((r >> 8) % KF_COUNT), (int)(1 + (r >> 16) % KI_LAST));
        if (!keymap_valid(&m)) break;
    }
    CHECK(keymap_valid(&m));
}

static void one_after_another(void)
{
    static const uint8_t k_in[KF_COUNT] = {5, 4, KI_B, 2, 1, 3, KI_A};
    keymap_t m;
    keymap_seq_t s;
    keymap_default(&m);
    keymap_seq_start(&s, &m);
    CHECK(keymap_seq_key(&s, 0) == KMS_BAD && keymap_seq_key(&s, KI_LAST + 1) == KMS_BAD);
    for (int i = 0; i < KF_COUNT - 1; i++) {
        CHECK(s.active && s.step == i);
        CHECK(keymap_seq_key(&s, k_in[i]) == (i < KF_COUNT - 2 ? KMS_NEXT : KMS_DONE));
        CHECK(keymap_valid(&s.map)); /* may be saved at any time */
        for (int f = 0; f <= i; f++) CHECK(s.map.in[f] == k_in[f]);
        if (s.active) CHECK(keymap_seq_key(&s, k_in[i]) == KMS_TAKEN && s.step == i + 1);
    }
    CHECK(!s.active && !memcmp(s.map.in, k_in, sizeof(k_in))); /* BOMB got what was left */
    CHECK(keymap_seq_key(&s, 1) == KMS_BAD);
}

/* places:  0 . 1 .
 *          . 2 . .
 *          3 . . 4   given in a mixed order */
static void cursor_moves(void)
{
    static const nav_pt_t p[] = {{50, 90}, {0, 30}, {90, 90}, {10, 60}, {0, 90}, {60, 30}};
    enum { E, A, F, C, D, B }; /* A B / C / D E F in reading order */
    CHECK(nav_move(p, 6, -1, 0, 0) == A && nav_move(p, 6, -1, -1, 0) == A && nav_move(p, 0, -1, 1, 0) == -1);
    static const int order[] = {A, B, C, D, E, F};
    for (int i = 0; i < 6; i++) {
        CHECK(nav_move(p, 6, order[i], 1, 0) == order[(i + 1) % 6]);
        CHECK(nav_move(p, 6, order[i], -1, 0) == order[(i + 5) % 6]);
    }
    CHECK(nav_move(p, 6, A, 0, 1) == C && nav_move(p, 6, B, 0, 1) == C); /* the next row with a place */
    CHECK(nav_move(p, 6, C, 0, 1) == D && nav_move(p, 6, C, 0, -1) == A);
    CHECK(nav_move(p, 6, B, 0, -1) == E); /* over the top; x 50 is nearer to 60 than 90 */
    CHECK(nav_move(p, 6, F, 0, 1) == B && nav_move(p, 6, D, 0, 1) == A);
    CHECK(nav_move(p, 6, C, 0, 0) == C);
    CHECK(nav_move(p, 1, 0, 0, 1) == 0 && nav_move(p, 1, 0, -1, 0) == 0);
}

void suite_keys(void);
void suite_keys(void)
{
    RUN(default_keys);
    RUN(assign_swaps);
    RUN(one_after_another);
    RUN(cursor_moves);
}
