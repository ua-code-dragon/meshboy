#include "testfw.h"
#include "../src/core/crc32.h"
#include "../src/core/img_rle.h"
#include "../src/gfx/images.h"

/* 4 x level 0, 1 x level 15, 16 x level 5 = 21 px */
static const uint8_t k_rle[] = {0x30, 0x0F, 0xF5};
static const uint8_t k_expect[21] = {0, 0, 0, 0, 15, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5};

static void test_decode_chunks(void)
{
    img_t im = {7, 3, sizeof(k_rle), 0, k_rle};
    img_rle_t d;
    img_rle_init(&d, &im);
    uint8_t out[21];
    for (int row = 0; row < 3; row++) {
        CHECK_EQ_INT(img_rle_read(&d, out + row * 7, 7), 7); /* runs cross rows */
    }
    CHECK(memcmp(out, k_expect, sizeof(out)) == 0);
    CHECK(img_rle_complete(&d));
    CHECK_EQ_INT(img_rle_read(&d, out, 5), 0); /* nothing past the end */
}

static void test_verify_crc(void)
{
    uint32_t crc = crc32_update(0, k_expect, sizeof(k_expect));
    img_t good = {21, 1, sizeof(k_rle), crc, k_rle};
    CHECK(img_rle_verify(&good));
    img_t bad_crc = {21, 1, sizeof(k_rle), crc ^ 1u, k_rle};
    CHECK(!img_rle_verify(&bad_crc));
}

static void test_truncated_and_overlong(void)
{
    /* stream holds 21 px but image claims 25: padded with 0, error set */
    img_t trunc = {5, 5, sizeof(k_rle), 0, k_rle};
    img_rle_t d;
    img_rle_init(&d, &trunc);
    uint8_t out[25];
    memset(out, 0xAA, sizeof(out));
    CHECK_EQ_INT(img_rle_read(&d, out, 25), 25);
    CHECK(d.error);
    CHECK_EQ_INT(out[24], 0);
    CHECK(!img_rle_complete(&d));
    CHECK(!img_rle_verify(&trunc));

    /* stream holds 21 px but image claims 20: last run not consumed */
    img_t over = {20, 1, sizeof(k_rle), crc32_update(0, k_expect, 20), k_rle};
    CHECK(!img_rle_verify(&over));
    /* trailing byte after a complete image is also rejected */
    static const uint8_t extra[] = {0x30, 0x0F, 0xF5, 0x00};
    img_t tail = {21, 1, sizeof(extra), crc32_update(0, k_expect, 21), extra};
    CHECK(!img_rle_verify(&tail));
    img_t empty = {0, 0, 0, 0, NULL};
    CHECK(!img_rle_verify(&empty));
}

static void check_asset(const img_t *im, int max_w, int max_h)
{
    CHECK(im->w >= 16 && im->w <= max_w);
    CHECK(im->h >= 16 && im->h <= max_h);
    CHECK(img_rle_verify(im));
    /* every byte is a valid run; count lit pixels (art present, not blank) */
    img_rle_t d;
    img_rle_init(&d, im);
    uint8_t row[480];
    uint32_t lit = 0, total = 0;
    for (int y = 0; y < im->h; y++) {
        img_rle_read(&d, row, im->w);
        for (int x = 0; x < im->w; x++) {
            lit += row[x] > 0;
            total++;
        }
    }
    CHECK(lit > total / 10);
    CHECK(lit < total);

    /* any single corrupted byte is caught by the CRC or length check */
    static uint8_t copy[65536];
    CHECK(im->rle_len <= sizeof(copy));
    if (im->rle_len <= sizeof(copy)) {
        memcpy(copy, im->rle, im->rle_len);
        copy[im->rle_len / 2] ^= 0x01; /* level changes */
        img_t c = *im;
        c.rle = copy;
        CHECK(!img_rle_verify(&c));
    }
}

static void test_generated_assets(void)
{
    check_asset(&img_mascot_splash, IMG_SPLASH_MAX_W, IMG_SPLASH_MAX_H);
    check_asset(&img_mascot_saver, IMG_SAVER_MAX_W, IMG_SAVER_MAX_H);
}

void suite_img(void)
{
    printf("[img_rle]\n");
    RUN(test_decode_chunks);
    RUN(test_verify_crc);
    RUN(test_truncated_and_overlong);
    RUN(test_generated_assets);
}
