/* protobuf codec, SHA-256, Meshboy message format, settings, button detection */
#include "../../crowpanel_diag/tests/testfw.h"
#include "core/btnprobe.h"
#include "core/mbproto.h"
#include "core/pbuf.h"
#include "core/settings.h"
#include "core/sha256.h"

static void pb_roundtrip(void)
{
    uint8_t b[64];
    pbw_t w;
    pbr_t r;
    pbf_t f;
    pbw_init(&w, b, sizeof(b));
    pbw_varint(&w, 1, 300);
    pbw_fixed32(&w, 2, 0xDEADBEEF);
    pbw_bytes(&w, 104, "abc", 3);
    pbw_varint(&w, 9, (uint64_t)(int64_t)-5);
    CHECK(!w.err);
    pbr_init(&r, b, w.len);
    CHECK(pbr_next(&r, &f) == 1 && f.field == 1 && f.v == 300);
    CHECK(pbr_next(&r, &f) == 1 && f.field == 2 && f.v == 0xDEADBEEF);
    CHECK(pbr_next(&r, &f) == 1 && f.field == 104 && f.len == 3 && !memcmp(f.data, "abc", 3));
    CHECK(pbr_next(&r, &f) == 1 && (int32_t)(uint32_t)f.v == -5);
    CHECK(pbr_next(&r, &f) == 0);
    uint8_t c[64];
    pbw_t x;
    const uint8_t drop[] = {1, 9};
    pbw_init(&x, c, sizeof(c));
    CHECK(pbw_copy_except(&x, b, w.len, drop, 2));
    pbr_init(&r, c, x.len);
    CHECK(pbr_next(&r, &f) == 1 && f.field == 2);
    CHECK(pbr_next(&r, &f) == 1 && f.field == 104);
    CHECK(pbr_next(&r, &f) == 0);
    pbw_init(&x, c, 4);
    pbw_fixed32(&x, 2, 1);
    CHECK(x.err); /* does not fit: reported, not overrun */
    for (size_t cut = 1; cut < w.len; cut++) { /* truncated input never reads past the end */
        uint8_t *h = malloc(cut);
        memcpy(h, b, cut);
        pbr_init(&r, h, cut);
        while (pbr_next(&r, &f) > 0) {}
        free(h);
    }
}

static void sha_vectors(void)
{
    static const struct { const char *in, *hex; } v[] = {
        {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
        {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
         "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"},
    };
    for (int i = 0; i < 3; i++) {
        uint8_t h[32];
        char s[65];
        sha256(v[i].in, strlen(v[i].in), h);
        for (int k = 0; k < 32; k++) snprintf(s + 2 * k, 3, "%02x", h[k]);
        CHECK(!strcmp(s, v[i].hex));
    }
}

static void message_format(void)
{
    uint8_t b[MBP_MAX];
    char text[MBP_TEXT_MAX + 1];
    memset(text, 'x', MBP_TEXT_MAX);
    text[MBP_TEXT_MAX] = 0;
    mbp_msg_t m = {.type = MBP_TEXT, .flags = MBF_UNIX | MBF_WANT_ACK, .id = 0xBEEF, .time = 1797800000u,
                   .from = "Оленка", .to = "Тарас", .body = (const uint8_t *)"Привіт", .body_len = 12};
    size_t n = mbp_encode(&m, b, sizeof(b));
    CHECK_EQ_INT(n, 13 + 12 + 10 + 12);
    static const uint8_t head[] = {'M', 'B', 1, 1, 3, 0xEF, 0xBE};
    CHECK(!memcmp(b, head, sizeof(head))); /* the layout in docs/PROTOCOL.md */
    mbp_msg_t d;
    CHECK(mbp_decode(b, n, &d) == MBP_OK);
    CHECK(d.id == 0xBEEF && d.time == 1797800000u && !strcmp(d.from, "Оленка") && !strcmp(d.to, "Тарас"));
    CHECK(d.body_len == 12 && !memcmp(d.body, "Привіт", 12));
    /* the longest message with the longest names fits */
    memset(m.from, 'a', MBP_NICK_MAX); m.from[MBP_NICK_MAX] = 0;
    memset(m.to, 'b', MBP_NICK_MAX); m.to[MBP_NICK_MAX] = 0;
    m.body = (const uint8_t *)text;
    m.body_len = MBP_TEXT_MAX;
    CHECK_EQ_INT(mbp_encode(&m, b, sizeof(b)), MBP_HEAD_MAX + MBP_TEXT_MAX);
    CHECK(MBP_HEAD_MAX + MBP_TEXT_MAX <= MTC_PAYLOAD_MAX);
    /* damaged input */
    n = mbp_encode(&m, b, sizeof(b));
    for (size_t cut = 0; cut < MBP_HEAD_MAX; cut++) {
        uint8_t *h = malloc(cut + 1);
        memcpy(h, b, cut);
        CHECK(mbp_decode(h, cut, &d) != MBP_OK);
        free(h);
    }
    b[2] = 2;
    CHECK(mbp_decode(b, n, &d) == MBP_OTHER_VERSION);
    CHECK(mbp_decode((const uint8_t *)"hello", 5, &d) == MBP_NOT_OURS);
    uint32_t rng = 12345;
    for (int i = 0; i < 20000; i++) {
        uint8_t r[64];
        size_t len = (rng >> 8) % sizeof(r);
        for (size_t k = 0; k < len; k++) { rng = rng * 1103515245u + 12345u; r[k] = (uint8_t)(rng >> 16); }
        if (len > 2) { r[0] = 'M'; r[1] = 'B'; r[2] = 1; }
        if (mbp_decode(r, len, &d) == MBP_OK) CHECK(mbp_nick_ok(d.from));
    }
    CHECK(mbp_nick_ok("Єва") && !mbp_nick_ok("") && !mbp_nick_ok(" a") && !mbp_nick_ok("a\n") &&
          !mbp_nick_ok("\xD0") && !mbp_nick_ok("123456789012345678901"));
}

static void settings_rules(void)
{
    mb_settings_t s;
    mtc_want_t w;
    char fp[9];
    mbs_default(&s, "DF63407143733134");
    CHECK(mbs_valid(&s) && !strcmp(s.nick, "MB-3134"));
    mbs_want(&s, &w);
    CHECK(w.region == 3 && w.preset == 0 && w.role == 0 && !strcmp(w.ch_name, "Meshboy"));
    CHECK(w.set_psk && mbs_key_is_standard(w.psk, 32)); /* a new device needs no phrase */
    mbs_fingerprint(w.psk, 32, fp);
    CHECK(!strcmp(fp, "5DF6E0E2"));
    CHECK(!strcmp(w.short_name, "MB-3") && !strcmp(w.long_name, "MB-3134"));
    strcpy(s.nick, "Оленка");
    mbs_want(&s, &w);
    CHECK(!strcmp(w.short_name, "Ол")); /* whole letters only */
    mbs_key_from_passphrase(&s, "");
    CHECK(s.key_mode == MBS_KEY_SET && mbs_key_public(s.psk, 32)); /* SHA-256("") is known to all */
    mbs_key_from_passphrase(&s, "a long phrase");
    CHECK(!mbs_key_is_standard(s.psk, 32) && !mbs_key_is_standard((const uint8_t *)"\x01", 1));
    CHECK(!mbs_key_public(s.psk, 32) && mbs_key_public((const uint8_t *)"\x01", 1) && mbs_key_public(NULL, 0));
    mbs_fingerprint(s.psk, 32, fp);
    CHECK(strlen(fp) == 8);
    s.nick[0] = 0;
    CHECK(!mbs_valid(&s));
    CHECK(sizeof(mb_settings_t) < 4000);
}

/* pin models: what a reading gives with the pull-up and the pull-down */
typedef enum { W_OPEN, W_GND, W_VCC } wire_t;
static bool feed(bprobe_t *b, int i, wire_t w, uint32_t *t, uint32_t ms)
{
    bool hit = false;
    for (uint32_t e = *t + ms; *t < e; *t += 10) hit |= bp_feed(b, i, w != W_GND, w == W_VCC, *t);
    return hit;
}

static void button_detection(void)
{
    static const uint8_t pins[3] = {2, 3, 19};
    bprobe_t b;
    uint32_t t = 1000;
    bp_init(&b, pins, 3);
    /* 0: bare button to GND; 1: module with pull-up resistor; 2: bare button to 3V3 */
    static const wire_t idle[3] = {W_OPEN, W_VCC, W_OPEN}, down[3] = {W_GND, W_GND, W_VCC};
    for (int i = 0; i < 3; i++) CHECK(!feed(&b, i, idle[i], &t, 200));
    for (int i = 0; i < 3; i++) {
        CHECK(!feed(&b, i, down[i], &t, 20)); /* bounce is ignored */
        CHECK(!feed(&b, i, idle[i], &t, 100));
        CHECK(feed(&b, i, down[i], &t, 200));
        CHECK(b.p[i].down && b.p[i].presses == 1);
        CHECK(!feed(&b, i, idle[i], &t, 200)); /* releasing is not a press */
        CHECK(feed(&b, i, down[i], &t, 100) && b.p[i].presses == 2);
        CHECK(!feed(&b, i, idle[i], &t, 100));
    }
    /* held while the device starts: learns the true resting state later */
    bp_init(&b, pins, 1);
    feed(&b, 0, W_GND, &t, 500);
    CHECK(feed(&b, 0, W_OPEN, &t, BP_RELEARN_MS + 1000)); /* one false press, then */
    CHECK(feed(&b, 0, W_GND, &t, 200));
    CHECK(!feed(&b, 0, W_OPEN, &t, 200));
}

void suite_wire(void);
void suite_wire(void)
{
    RUN(pb_roundtrip);
    RUN(sha_vectors);
    RUN(message_format);
    RUN(settings_rules);
    RUN(button_detection);
}
