#include "pbuf.h"
#include <string.h>

void pbw_init(pbw_t *w, uint8_t *buf, size_t cap)
{
    w->p = buf;
    w->cap = cap;
    w->len = 0;
    w->err = false;
}

void pbw_raw(pbw_t *w, const void *data, size_t len)
{
    if (w->err || len > w->cap - w->len) {
        w->err = true;
        return;
    }
    if (len) memcpy(w->p + w->len, data, len);
    w->len += len;
}

static void put_varint(pbw_t *w, uint64_t v)
{
    uint8_t b[10];
    size_t n = 0;
    do {
        b[n] = (uint8_t)(v & 0x7F);
        v >>= 7;
        if (v) b[n] |= 0x80;
        n++;
    } while (v);
    pbw_raw(w, b, n);
}

static void put_tag(pbw_t *w, uint32_t field, uint8_t wt)
{
    put_varint(w, ((uint64_t)field << 3) | wt);
}

void pbw_varint(pbw_t *w, uint32_t field, uint64_t v)
{
    put_tag(w, field, PB_VARINT);
    put_varint(w, v);
}

void pbw_fixed32(pbw_t *w, uint32_t field, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    put_tag(w, field, PB_FIXED32);
    pbw_raw(w, b, 4);
}

void pbw_bytes(pbw_t *w, uint32_t field, const void *data, size_t len)
{
    put_tag(w, field, PB_LEN);
    put_varint(w, len);
    pbw_raw(w, data, len);
}

void pbr_init(pbr_t *r, const uint8_t *data, size_t len)
{
    r->p = data;
    r->end = data + len;
}

static bool get_varint(pbr_t *r, uint64_t *v)
{
    uint64_t out = 0;
    for (int shift = 0; shift < 70; shift += 7) {
        if (r->p >= r->end) return false;
        uint8_t b = *r->p++;
        if (shift < 64) out |= (uint64_t)(b & 0x7F) << shift;
        if (!(b & 0x80)) {
            *v = out;
            return true;
        }
    }
    return false;
}

int pbr_next(pbr_t *r, pbf_t *f)
{
    if (r->p >= r->end) return 0;
    memset(f, 0, sizeof(*f));
    f->raw = r->p;
    uint64_t tag;
    if (!get_varint(r, &tag) || (tag >> 3) == 0 || (tag >> 3) > 0x1FFFFFFFu) return -1;
    f->field = (uint32_t)(tag >> 3);
    f->wt = (uint8_t)(tag & 7);
    size_t left;
    switch (f->wt) {
    case PB_VARINT:
        if (!get_varint(r, &f->v)) return -1;
        break;
    case PB_FIXED32:
    case PB_FIXED64: {
        size_t n = f->wt == PB_FIXED32 ? 4 : 8;
        if ((size_t)(r->end - r->p) < n) return -1;
        for (size_t i = 0; i < n; i++) f->v |= (uint64_t)r->p[i] << (8 * i);
        r->p += n;
        break;
    }
    case PB_LEN: {
        uint64_t n;
        if (!get_varint(r, &n)) return -1;
        left = (size_t)(r->end - r->p);
        if (n > left) return -1;
        f->data = r->p;
        f->len = (size_t)n;
        r->p += n;
        break;
    }
    default:
        return -1; /* groups are not used by Meshtastic */
    }
    f->raw_len = (size_t)(r->p - f->raw);
    return 1;
}

bool pbw_copy_except(pbw_t *w, const uint8_t *src, size_t len, const uint8_t *drop, size_t ndrop)
{
    pbr_t r;
    pbf_t f;
    int rc;
    pbr_init(&r, src, len);
    while ((rc = pbr_next(&r, &f)) > 0) {
        bool skip = false;
        for (size_t i = 0; i < ndrop; i++) skip |= drop[i] == f.field;
        if (!skip) pbw_raw(w, f.raw, f.raw_len);
    }
    return rc == 0;
}
