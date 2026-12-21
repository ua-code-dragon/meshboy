#include "testfw.h"
#include "../src/core/debounce.h"

static void test_bounce_and_counts(void)
{
    dbtn_t b;
    dbtn_init(&b, 25, 500, 150);
    uint64_t t = 0;
    dbtn_update(&b, false, t);
    int presses = 0, releases = 0;
    for (int n = 0; n < 50; n++) {
        /* contact bounce: 3 ms toggles for 9 ms, then solid press 120 ms */
        for (int k = 0; k < 3; k++) {
            t += 1500; int e = dbtn_update(&b, true, t); presses += !!(e & DBTN_EV_PRESS);
            t += 1500; e = dbtn_update(&b, false, t); releases += !!(e & DBTN_EV_RELEASE);
        }
        for (int ms = 0; ms < 120; ms++) {
            t += 1000; int e = dbtn_update(&b, true, t);
            presses += !!(e & DBTN_EV_PRESS); releases += !!(e & DBTN_EV_RELEASE);
        }
        for (int ms = 0; ms < 100; ms++) {
            t += 1000; int e = dbtn_update(&b, false, t);
            presses += !!(e & DBTN_EV_PRESS); releases += !!(e & DBTN_EV_RELEASE);
        }
    }
    CHECK_EQ_INT(presses, 50);
    CHECK_EQ_INT(releases, 50);
    CHECK_EQ_INT(b.presses, 50);
    CHECK(b.last_hold_ms >= 115 && b.last_hold_ms <= 125);
    CHECK_EQ_INT(b.repeats, 0);
}

static void test_hold_repeat(void)
{
    dbtn_t b;
    dbtn_init(&b, 25, 500, 150);
    uint64_t t = 0;
    dbtn_update(&b, false, t);
    int rep = 0;
    for (int ms = 0; ms < 1000; ms++) {
        t += 1000;
        rep += !!(dbtn_update(&b, true, t) & DBTN_EV_REPEAT);
    }
    /* press at 25 ms, repeats at 525, 675, 825, 975 */
    CHECK_EQ_INT(rep, 4);
    CHECK(dbtn_hold_ms(&b, t) >= 970);
}

void suite_debounce(void)
{
    RUN(test_bounce_and_counts);
    RUN(test_hold_repeat);
}
