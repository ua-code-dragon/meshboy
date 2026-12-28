#ifndef IMG_RLE_H
#define IMG_RLE_H
/*
 * 16-level run-length encoded bitmaps (splash / screensaver art), produced by
 * tools/gen_image.py. One byte per run: ((run_length - 1) << 4) | level, run
 * length 1..16, level 0..15 (0 = off, 15 = full phosphor green). Runs cross
 * row boundaries. The decoder is streaming (no image-sized buffer) and never
 * reads past rle + rle_len.
 */
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t w, h;
    uint32_t rle_len;
    uint32_t crc32;     /* CRC-32 of the decoded level stream, 1 byte per pixel */
    const uint8_t *rle;
} img_t;

typedef struct {
    const uint8_t *p, *end;
    uint32_t left;      /* pixels still expected */
    uint8_t run, val;   /* remainder of the current run */
    bool error;         /* stream shorter or longer than w*h */
} img_rle_t;

void img_rle_init(img_rle_t *d, const img_t *img);
/* Writes exactly n levels (or fewer if the image is complete). Missing data
 * (truncated stream) is padded with level 0 and sets d->error. Returns the
 * number of levels written. */
uint32_t img_rle_read(img_rle_t *d, uint8_t *out, uint32_t n);
/* After the last pixel: true if the stream ended exactly there. */
bool img_rle_complete(const img_rle_t *d);
/* Full decode: exact length, no trailing bytes, CRC matches. */
bool img_rle_verify(const img_t *img);
#endif
