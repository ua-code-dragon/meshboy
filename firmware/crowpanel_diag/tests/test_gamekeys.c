#include "testfw.h"
#include "../src/core/gamekeys.h"

static void test_default_and_valid(void)
{
    gk_map_t m;
    gk_default(&m);
    CHECK(gk_valid(&m));
    CHECK(gk_is_default(&m));
    CHECK_EQ_INT(m.key[GF_UP], 2);
    CHECK_EQ_INT(m.key[GF_DOWN], 3);
    CHECK_EQ_INT(m.key[GF_FIRE], 4);
    CHECK_EQ_INT(m.key[GF_BOMB], 1);
    CHECK_EQ_INT(m.key[GF_PAUSE], 5);
    CHECK_EQ_INT(gk_func_of(&m, 4), GF_FIRE);
    CHECK_EQ_INT(gk_func_of(&m, 1), GF_BOMB);
    CHECK_EQ_INT(gk_func_of(&m, 0), -1);
    CHECK(strcmp(gk_func_name(GF_BOMB), "BOMB") == 0);

    gk_map_t bad = m;
    bad.key[GF_DOWN] = 2; /* duplicate of UP */
    CHECK(!gk_valid(&bad));
    bad = m;
    bad.key[GF_FIRE] = 0;
    CHECK(!gk_valid(&bad));
    bad = m;
    bad.key[GF_FIRE] = 6;
    CHECK(!gk_valid(&bad));
    memset(&bad, 0xFF, sizeof(bad)); /* erased flash */
    CHECK(!gk_valid(&bad));
}

static void test_assign_swaps(void)
{
    gk_map_t m;
    gk_default(&m);
    CHECK(gk_assign(&m, GF_PAUSE, 4)); /* FIRE held 4 */
    CHECK_EQ_INT(m.key[GF_PAUSE], 4);
    CHECK_EQ_INT(m.key[GF_FIRE], 5);
    CHECK(gk_valid(&m));
    CHECK(!gk_is_default(&m));
    CHECK(gk_assign(&m, GF_PAUSE, 4)); /* same key: no change */
    CHECK_EQ_INT(m.key[GF_FIRE], 5);
    CHECK(!gk_assign(&m, GF_UP, 0));
    CHECK(!gk_assign(&m, GF_UP, 6));
    CHECK(!gk_assign(&m, GF_COUNT, 1));
    CHECK(gk_valid(&m));

    /* any sequence of assignments keeps the map one-to-one */
    uint32_t r = 12345;
    int bad = 0;
    for (int i = 0; i < 2000; i++) {
        r = r * 1103515245u + 12345u;
        gk_assign(&m, (gk_func_t)((r >> 8) % GF_COUNT), (uint8_t)(1 + (r >> 16) % GK_KEYS));
        bad += !gk_valid(&m);
    }
    CHECK_EQ_INT(bad, 0);
}

static void test_sequence(void)
{
    gk_map_t start, m;
    gk_default(&start);
    gk_seq_t s;
    gk_seq_start(&s, &start);
    CHECK(s.active);
    CHECK_EQ_INT(gk_seq_key(&s, 5), GKS_NEXT); /* UP */
    CHECK_EQ_INT(s.step, 1);
    CHECK_EQ_INT(gk_seq_key(&s, 5), GKS_TAKEN); /* same key again: rejected */
    CHECK_EQ_INT(s.step, 1);
    CHECK_EQ_INT(gk_seq_key(&s, 0), GKS_BAD_KEY);
    CHECK_EQ_INT(gk_seq_key(&s, 4), GKS_NEXT);  /* DOWN */
    CHECK_EQ_INT(gk_seq_key(&s, 3), GKS_NEXT);  /* FIRE */
    CHECK_EQ_INT(gk_seq_key(&s, 2), GKS_NEXT);  /* BOMB */
    CHECK_EQ_INT(gk_seq_key(&s, 1), GKS_DONE);  /* PAUSE */
    CHECK(!s.active);
    CHECK_EQ_INT(gk_seq_key(&s, 1), GKS_IDLE);
    m = s.map;
    CHECK(gk_valid(&m));
    CHECK_EQ_INT(m.key[GF_UP], 5);
    CHECK_EQ_INT(m.key[GF_PAUSE], 1);
    /* the start map is untouched (cancel = keep it) */
    CHECK(gk_is_default(&start));
}

void suite_gamekeys(void)
{
    printf("[gamekeys]\n");
    RUN(test_default_and_valid);
    RUN(test_assign_swaps);
    RUN(test_sequence);
}
