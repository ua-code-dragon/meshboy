/* CRC-32 and UTF-8 editing test vectors (see docs/TEST_VECTORS.md). */
#include "testfw.h"
#include "../src/core/crc32.h"
#include "../src/core/utf8.h"
#include "../src/config.h"

static void test_crc32(void)
{
    CHECK_EQ_INT(crc32_update(0, "123456789", 9), 0xCBF43926u);
    uint32_t c = crc32_update(0, "1234", 4);
    c = crc32_update(c, "56789", 5);
    CHECK_EQ_INT(c, 0xCBF43926u);
    CHECK_EQ_INT(crc32_update(0, "", 0), 0);
}

static void test_utf8_codec(void)
{
    char b[4];
    uint32_t cp;
    CHECK_EQ_INT(utf8_encode(0x41, b), 1);
    CHECK_EQ_INT(utf8_encode(0x490, b), 2); /* Ґ */
    CHECK((uint8_t)b[0] == 0xD2 && (uint8_t)b[1] == 0x90);
    CHECK_EQ_INT(utf8_decode(b, 2, &cp), 2);
    CHECK_EQ_INT(cp, 0x490);
    CHECK_EQ_INT(utf8_encode(0x20AC, b), 3);
    CHECK_EQ_INT(utf8_encode(0x1F600, b), 4);
    CHECK_EQ_INT(utf8_encode(0xD800, b), 0);  /* surrogate */
    CHECK_EQ_INT(utf8_encode(0x110000, b), 0);
    CHECK_EQ_INT(utf8_encode(0, b), 0);
    CHECK_EQ_INT(utf8_decode("\xC0\xAF", 2, &cp), -1);     /* overlong '/' */
    CHECK_EQ_INT(utf8_decode("\xED\xA0\x80", 3, &cp), -1); /* surrogate */
    CHECK_EQ_INT(utf8_decode("\xD2", 1, &cp), -1);         /* truncated */
    CHECK_EQ_INT(utf8_decode("\x80", 1, &cp), -1);         /* stray continuation */
    CHECK(utf8_validate(CFG_KBD_REFERENCE, strlen(CFG_KBD_REFERENCE)));
    CHECK_EQ_INT(utf8_count_cps(CFG_KBD_REFERENCE), 28);
    CHECK_EQ_INT(utf8_first_mismatch("Ґанок", "Ґанок"), -1);
    CHECK_EQ_INT(utf8_first_mismatch("Ґанок", "Ганок"), 0);
    CHECK_EQ_INT(utf8_first_mismatch("з'їв", "з’їв"), 1); /* ASCII vs U+2019 apostrophe */
    CHECK_EQ_INT(utf8_first_mismatch("abc", "ab"), 2);
}

/* screen helpers for translated text: whole letters, exact columns */
static void test_utf8_screen(void)
{
    char o[32];
    CHECK(!strcmp(utf8_pad(o, sizeof o, "ЗБІЙ", 6), "ЗБІЙ  "));      /* 8 bytes + 2 spaces */
    CHECK(!strcmp(utf8_pad(o, sizeof o, "ПРОЙДЕНО", 4), "ПРОЙ"));    /* cut at a letter */
    CHECK(!strcmp(utf8_pad(o, sizeof o, "ok", 0), ""));
    CHECK(!strcmp(utf8_pad(o, 6, "Ґанок", 5), "Ґа "));               /* buffer full: 2 letters, 1 space */
    CHECK(!strcmp(utf8_pad(o, 4, "abcdef", 6), "abc"));
    char t[16];
    strcpy(t, "Ґа\xD0");                /* lead byte alone */
    utf8_trim_partial(t);
    CHECK(!strcmp(t, "Ґа"));
    strcpy(t, "a\xE2\x86");            /* 2 of 3 bytes of an arrow */
    utf8_trim_partial(t);
    CHECK(!strcmp(t, "a"));
    strcpy(t, "a\xE2\x86\x90");        /* complete arrow stays */
    utf8_trim_partial(t);
    CHECK(!strcmp(t, "a\xE2\x86\x90"));
    strcpy(t, "\x90");
    utf8_trim_partial(t);
    CHECK(!strcmp(t, ""));
    strcpy(t, "abc");
    utf8_trim_partial(t);
    CHECK(!strcmp(t, "abc"));
}

static void test_utf8_editing(void)
{
    utf8_text_t t;
    utf8_text_init(&t, 16, 8);
    /* Ukrainian letters and apostrophe */
    CHECK(utf8_text_append_cp(&t, 0x490)); /* Ґ */
    CHECK(utf8_text_append_cp(&t, 0x454)); /* є */
    CHECK(utf8_text_append_cp(&t, '\''));
    CHECK(utf8_text_append_cp(&t, 0x457)); /* ї */
    CHECK_EQ_INT(t.len_cps, 4);
    CHECK_EQ_INT(t.len_bytes, 7);
    CHECK(strcmp(t.buf, "Ґє'ї") == 0);
    /* backspace removes a whole 2-byte code point */
    CHECK(utf8_text_backspace(&t));
    CHECK(strcmp(t.buf, "Ґє'") == 0);
    CHECK_EQ_INT(t.len_bytes, 5);
    CHECK(utf8_text_backspace(&t));
    CHECK(utf8_text_backspace(&t));
    CHECK(strcmp(t.buf, "Ґ") == 0);
    CHECK(utf8_text_backspace(&t));
    CHECK_EQ_INT(t.len_bytes, 0);
    CHECK(!utf8_text_backspace(&t)); /* empty */
    /* 4-byte sequence removed atomically */
    CHECK(utf8_text_append_cp(&t, 'a'));
    CHECK(utf8_text_append_cp(&t, 0x1F600));
    CHECK_EQ_INT(t.len_bytes, 5);
    CHECK(utf8_text_backspace(&t));
    CHECK(strcmp(t.buf, "a") == 0);
    utf8_text_clear(&t);
    /* code-point limit: 8 */
    for (int i = 0; i < 8; i++) CHECK(utf8_text_append_cp(&t, 'x'));
    CHECK(!utf8_text_append_cp(&t, 'y'));
    CHECK(t.overflow);
    CHECK_EQ_INT(t.len_cps, 8);
    utf8_text_clear(&t);
    CHECK(!t.overflow);
    /* byte limit: 16 bytes -> 8 Cyrillic letters fit (16 bytes), none more */
    for (int i = 0; i < 8; i++) CHECK(utf8_text_append_cp(&t, 0x456));
    CHECK_EQ_INT(t.len_bytes, 16);
    CHECK(!utf8_text_append_cp(&t, 'a'));
    utf8_text_clear(&t);
    /* byte limit hit before cp limit: 7 x 2-byte = 14 bytes; 3-byte char rejected */
    for (int i = 0; i < 7; i++) CHECK(utf8_text_append_cp(&t, 0x456));
    CHECK(!utf8_text_append_cp(&t, 0x2019)); /* ’ is 3 bytes: 17 > 16 */
    CHECK(t.overflow);
    CHECK(utf8_text_append_cp(&t, 'a')); /* 1 byte still fits */
    /* atomic string append */
    utf8_text_t u;
    utf8_text_init(&u, CFG_KBD_MAX_BYTES, CFG_KBD_MAX_CPS);
    CHECK(utf8_text_append_str(&u, CFG_KBD_REFERENCE));
    CHECK_EQ_INT(utf8_first_mismatch(u.buf, CFG_KBD_REFERENCE), -1);
    CHECK(!utf8_text_append_str(&u, "\xD2")); /* invalid UTF-8 rejected */
    utf8_text_init(&u, 8, 64);
    CHECK(!utf8_text_append_str(&u, "ҐҐҐҐҐ")); /* 10 bytes > 8: nothing appended */
    CHECK_EQ_INT(u.len_bytes, 0);
}

void suite_crc_utf8(void)
{
    RUN(test_crc32);
    RUN(test_utf8_codec);
    RUN(test_utf8_editing);
    RUN(test_utf8_screen);
}
