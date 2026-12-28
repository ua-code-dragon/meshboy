#include "utf8.h"
#include <string.h>

int utf8_encode(uint32_t cp, char out[4])
{
    if (cp == 0 || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
        return 0;
    }
    if (cp < 0x80u) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800u) {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u) {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        return 3;
    }
    out[0] = (char)(0xF0u | (cp >> 18));
    out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = (char)(0x80u | (cp & 0x3Fu));
    return 4;
}

int utf8_decode(const char *s, size_t len, uint32_t *cp)
{
    const uint8_t *p = (const uint8_t *)s;
    if (len == 0) {
        return -1;
    }
    uint8_t b0 = p[0];
    if (b0 < 0x80u) {
        *cp = b0;
        return 1;
    }
    int n;
    uint32_t v;
    uint32_t min;
    if ((b0 & 0xE0u) == 0xC0u) {
        n = 2; v = b0 & 0x1Fu; min = 0x80u;
    } else if ((b0 & 0xF0u) == 0xE0u) {
        n = 3; v = b0 & 0x0Fu; min = 0x800u;
    } else if ((b0 & 0xF8u) == 0xF0u) {
        n = 4; v = b0 & 0x07u; min = 0x10000u;
    } else {
        return -1;
    }
    if ((size_t)n > len) {
        return -1;
    }
    for (int i = 1; i < n; i++) {
        if ((p[i] & 0xC0u) != 0x80u) {
            return -1;
        }
        v = (v << 6) | (p[i] & 0x3Fu);
    }
    if (v < min || v > 0x10FFFFu || (v >= 0xD800u && v <= 0xDFFFu)) {
        return -1;
    }
    *cp = v;
    return n;
}

bool utf8_validate(const char *s, size_t len)
{
    size_t i = 0;
    while (i < len) {
        uint32_t cp;
        int n = utf8_decode(s + i, len - i, &cp);
        if (n < 0) {
            return false;
        }
        i += (size_t)n;
    }
    return true;
}

size_t utf8_count_cps(const char *s)
{
    size_t len = strlen(s);
    size_t i = 0, count = 0;
    while (i < len) {
        uint32_t cp;
        int n = utf8_decode(s + i, len - i, &cp);
        i += (n < 0) ? 1u : (size_t)n;
        count++;
    }
    return count;
}

int utf8_first_mismatch(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    size_t ia = 0, ib = 0;
    int idx = 0;
    while (ia < la && ib < lb) {
        uint32_t ca = 0, cb = 0;
        int na = utf8_decode(a + ia, la - ia, &ca);
        int nb = utf8_decode(b + ib, lb - ib, &cb);
        if (na < 0 || nb < 0 || ca != cb) {
            return idx;
        }
        ia += (size_t)na;
        ib += (size_t)nb;
        idx++;
    }
    return (ia == la && ib == lb) ? -1 : idx;
}

void utf8_text_init(utf8_text_t *t, uint16_t max_bytes, uint16_t max_cps)
{
    memset(t, 0, sizeof(*t));
    t->max_bytes = (max_bytes > UTF8_TEXT_CAP) ? UTF8_TEXT_CAP : max_bytes;
    t->max_cps = max_cps;
}

void utf8_text_clear(utf8_text_t *t)
{
    memset(t->buf, 0, sizeof(t->buf));
    t->len_bytes = 0;
    t->len_cps = 0;
    t->overflow = false;
}

bool utf8_text_append_cp(utf8_text_t *t, uint32_t cp)
{
    char enc[4];
    int n = utf8_encode(cp, enc);
    if (n == 0) {
        return false;
    }
    if ((uint32_t)t->len_bytes + (uint32_t)n > t->max_bytes ||
        (uint32_t)t->len_cps + 1u > t->max_cps) {
        t->overflow = true;
        return false;
    }
    memcpy(t->buf + t->len_bytes, enc, (size_t)n);
    t->len_bytes = (uint16_t)(t->len_bytes + n);
    t->buf[t->len_bytes] = '\0';
    t->len_cps++;
    t->overflow = false;
    return true;
}

bool utf8_text_append_str(utf8_text_t *t, const char *s)
{
    size_t len = strlen(s);
    if (len == 0) {
        return true;
    }
    if (!utf8_validate(s, len)) {
        return false;
    }
    size_t cps = utf8_count_cps(s);
    if ((size_t)t->len_bytes + len > t->max_bytes || (size_t)t->len_cps + cps > t->max_cps) {
        t->overflow = true;
        return false;
    }
    memcpy(t->buf + t->len_bytes, s, len);
    t->len_bytes = (uint16_t)(t->len_bytes + len);
    t->buf[t->len_bytes] = '\0';
    t->len_cps = (uint16_t)(t->len_cps + cps);
    t->overflow = false;
    return true;
}

bool utf8_text_backspace(utf8_text_t *t)
{
    if (t->len_bytes == 0) {
        return false;
    }
    uint16_t i = t->len_bytes;
    /* walk back over continuation bytes (at most 3) to the lead byte */
    do {
        i--;
    } while (i > 0 && ((uint8_t)t->buf[i] & 0xC0u) == 0x80u && (t->len_bytes - i) < 4);
    t->len_bytes = i;
    memset(t->buf + i, 0, sizeof(t->buf) - i);
    t->len_cps--;
    t->overflow = false;
    return true;
}

char *utf8_pad(char *out, size_t cap, const char *s, int cols)
{
    size_t o = 0, len = strlen(s), i = 0;
    int n = 0;
    if (!cap) return out;
    while (n < cols && i < len) {
        uint32_t cp;
        int k = utf8_decode(s + i, len - i, &cp);
        if (k < 0) k = 1;
        if (o + (size_t)k >= cap) break;
        memcpy(out + o, s + i, (size_t)k);
        o += (size_t)k;
        i += (size_t)k;
        n++;
    }
    while (n < cols && o + 1 < cap) {
        out[o++] = ' ';
        n++;
    }
    out[o] = '\0';
    return out;
}

void utf8_trim_partial(char *s)
{
    size_t len = strlen(s), i = len;
    /* back to the start of the last sequence: at most 3 continuation bytes */
    while (i > 0 && len - i < 4 && ((uint8_t)s[i - 1] & 0xC0u) == 0x80u) i--;
    if (i == 0) {
        if (len && ((uint8_t)s[0] & 0xC0u) == 0x80u) s[0] = '\0';
        return;
    }
    uint32_t cp;
    if (utf8_decode(s + i - 1, len - (i - 1), &cp) < 0) s[i - 1] = '\0';
}
