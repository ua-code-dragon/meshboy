/* Touch calibration tests on SIMULATED raw coordinates. */
#include "testfw.h"
#include "../src/core/touchcal.h"

static void test_vendor_default(void)
{
    touch_cal_t c;
    touchcal_vendor_default(&c, 350);
    CHECK(touchcal_record_valid(&c));
    float x, y;
    /* TFT_eSPI: xx=(ry-192)*480/3590, yy=(rx-335)*320/3362 */
    touchcal_apply(&c.m, 335 + 3362, 192 + 3590, &x, &y);
    CHECK_NEAR(x, 480.0, 1e-2);
    CHECK_NEAR(y, 320.0, 1e-2);
    touchcal_apply(&c.m, 335, 192, &x, &y);
    CHECK_NEAR(x, 0.0, 1e-3);
    CHECK_NEAR(y, 0.0, 1e-3);
    c.version = 99;
    CHECK(!touchcal_record_valid(&c));
}

static void test_solve_swapped_axes(void)
{
    /* SIMULATED panel: axes swapped and X mirrored, slight shear, +-2 raw noise */
    const float dx[5] = {30, 450, 30, 450, 240};
    const float dy[5] = {30, 30, 290, 290, 160};
    float rx[5], ry[5];
    int noise[5] = {2, -1, 0, 1, -2};
    for (int i = 0; i < 5; i++) {
        /* inverse model: rx from y, ry from mirrored x */
        rx[i] = 300.0f + dy[i] * 11.0f + dx[i] * 0.05f + noise[i];
        ry[i] = 3800.0f - dx[i] * 7.4f + noise[(i + 2) % 5];
    }
    touch_affine_t m;
    CHECK(touchcal_solve(rx, ry, dx, dy, 5, &m));
    CHECK(touchcal_plausible(&m));
    float rms, mx;
    int worst;
    touchcal_residuals(&m, rx, ry, dx, dy, 5, &rms, &mx, &worst);
    CHECK(mx < 1.0f);
    float loo;
    CHECK(touchcal_loo(rx, ry, dx, dy, 5, &loo, &worst));
    CHECK(loo < 3.0f);
    float x, y;
    touchcal_apply(&m, 300.0f + 100 * 11.0f + 200 * 0.05f, 3800.0f - 200 * 7.4f, &x, &y);
    CHECK_NEAR(x, 200.0, 1.0);
    CHECK_NEAR(y, 100.0, 1.0);
    /* a gross outlier tap is exposed by residuals */
    rx[2] += 600;
    CHECK(touchcal_solve(rx, ry, dx, dy, 5, &m));
    touchcal_residuals(&m, rx, ry, dx, dy, 5, &rms, &mx, &worst);
    CHECK(mx < 25.0f); /* plain residual hides the ~54 px bad tap ... */
    CHECK(touchcal_loo(rx, ry, dx, dy, 5, &loo, &worst));
    CHECK(loo > 25.0f); /* ... leave-one-out exposes it */
    CHECK_EQ_INT(worst, 2);
}

static void test_degenerate(void)
{
    float rx[3] = {100, 200, 300}, ry[3] = {100, 200, 300};
    float dx[3] = {10, 20, 30}, dy[3] = {10, 20, 30};
    touch_affine_t m;
    CHECK(!touchcal_solve(rx, ry, dx, dy, 3, &m)); /* collinear */
    CHECK(!touchcal_solve(rx, ry, dx, dy, 2, &m));
    touch_affine_t zero = {0, 0, 0, 0, 0, 0};
    CHECK(!touchcal_plausible(&zero));
}

static void test_verify(void)
{
    touch_verify_t v;
    touchverify_init(&v, 12.0f);
    float e;
    for (int i = 0; i < 18; i++) touchverify_add(&v, 100, 100, 100 + (i % 3), 100, &e);
    CHECK_NEAR(touchverify_pct(&v), 100.0, 1e-4);
    CHECK(touchverify_pass(&v, 95.0f));
    touchverify_add(&v, 100, 100, 120, 100, &e); /* 20 px */
    CHECK_NEAR(e, 20.0, 1e-4);
    CHECK_NEAR(touchverify_pct(&v), 100.0 * 18 / 19, 1e-3);
    CHECK(!touchverify_pass(&v, 95.0f)); /* 94.7% */
}

void suite_touchcal(void)
{
    RUN(test_vendor_default);
    RUN(test_solve_swapped_axes);
    RUN(test_degenerate);
    RUN(test_verify);
}
