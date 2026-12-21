#ifndef PBUF_H
#define PBUF_H
/*
 * Minimal protobuf wire-format writer and reader: only what the Meshtastic
 * client needs, no generated code and no allocation. Unknown fields are
 * skipped by the reader and kept by pbw_copy_except(), so settings this
 * firmware does not know about survive a read-modify-write.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PB_VARINT = 0, PB_FIXED64 = 1, PB_LEN = 2, PB_FIXED32 = 5 };

typedef struct {
    uint8_t *p;
    size_t cap, len;
    bool err; /* a write did not fit: the content is unusable */
} pbw_t;

void pbw_init(pbw_t *w, uint8_t *buf, size_t cap);
void pbw_raw(pbw_t *w, const void *data, size_t len);
void pbw_varint(pbw_t *w, uint32_t field, uint64_t v);
void pbw_fixed32(pbw_t *w, uint32_t field, uint32_t v);
void pbw_bytes(pbw_t *w, uint32_t field, const void *data, size_t len);

typedef struct {
    const uint8_t *p, *end;
} pbr_t;

typedef struct {
    uint32_t field;
    uint8_t wt;
    uint64_t v;          /* varint and fixed values */
    const uint8_t *data; /* PB_LEN */
    size_t len;
    const uint8_t *raw;  /* whole field including its tag */
    size_t raw_len;
} pbf_t;

void pbr_init(pbr_t *r, const uint8_t *data, size_t len);
int pbr_next(pbr_t *r, pbf_t *f); /* 1 = field, 0 = end, -1 = malformed */
/* Copy every field of src except the listed ones. False if src is malformed. */
bool pbw_copy_except(pbw_t *w, const uint8_t *src, size_t len, const uint8_t *drop, size_t ndrop);
#endif
