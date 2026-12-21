#ifndef UTF8_H
#define UTF8_H
/*
 * Bounded UTF-8 text buffer for the keyboard test.
 *
 * Editing model: END-ONLY. Characters are appended at the end; backspace
 * removes the last complete code point (never a single byte of a multibyte
 * sequence). There is no cursor movement.
 *
 * Limits: an append is rejected atomically (nothing is written) when it would
 * exceed max_cps code points OR max_bytes UTF-8 bytes; the overflow flag is
 * then set so the UI can show a warning. Invalid code points (surrogates,
 * > U+10FFFF, U+0000) are rejected.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UTF8_TEXT_CAP 256 /* storage capacity in bytes (excluding NUL) */

typedef struct {
    char buf[UTF8_TEXT_CAP + 1];
    uint16_t len_bytes;
    uint16_t len_cps;
    uint16_t max_bytes;
    uint16_t max_cps;
    bool overflow; /* last append was rejected because of a limit */
} utf8_text_t;

/* Encode cp into out (no NUL). Returns byte count 1..4, or 0 if invalid. */
int utf8_encode(uint32_t cp, char out[4]);
/* Strict decode of one code point. Returns bytes consumed (1..4) and sets *cp,
 * or returns -1 for an invalid/overlong/truncated sequence (caller should skip
 * one byte). */
int utf8_decode(const char *s, size_t len, uint32_t *cp);
bool utf8_validate(const char *s, size_t len);
/* Number of code points in a valid NUL-terminated string (invalid bytes count as 1). */
size_t utf8_count_cps(const char *s);
/* Index (in code points) of the first difference, or -1 if equal. */
int utf8_first_mismatch(const char *a, const char *b);

void utf8_text_init(utf8_text_t *t, uint16_t max_bytes, uint16_t max_cps);
void utf8_text_clear(utf8_text_t *t);
bool utf8_text_append_cp(utf8_text_t *t, uint32_t cp);
/* Append a whole UTF-8 string atomically (all or nothing). */
bool utf8_text_append_str(utf8_text_t *t, const char *s);
/* Remove the last code point. Returns false if the buffer was empty. */
bool utf8_text_backspace(utf8_text_t *t);

/* Screen text helpers. printf's %-8s and %.20s count bytes, and a Cyrillic
 * letter is 2 bytes: columns slip and a cut can split a letter. */
/* s cut or padded with spaces to exactly cols code points (whole letters),
 * in out of cap bytes. Returns out. */
char *utf8_pad(char *out, size_t cap, const char *s, int cols);
/* Drop an incomplete sequence at the end of s (after a byte-limited copy). */
void utf8_trim_partial(char *s);
#endif
