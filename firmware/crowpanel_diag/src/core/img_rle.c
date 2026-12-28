#include "img_rle.h"
#include "crc32.h"

void img_rle_init(img_rle_t *d, const img_t *img)
{
    d->p = img->rle;
    d->end = img->rle + img->rle_len;
    d->left = (uint32_t)img->w * img->h;
    d->run = 0;
    d->val = 0;
    d->error = false;
}

uint32_t img_rle_read(img_rle_t *d, uint8_t *out, uint32_t n)
{
    if (n > d->left) {
        n = d->left;
    }
    for (uint32_t i = 0; i < n; i++) {
        if (d->run == 0) {
            if (d->p < d->end) {
                uint8_t b = *d->p++;
                d->run = (uint8_t)((b >> 4) + 1);
                d->val = b & 0x0F;
            } else {
                d->error = true; /* truncated: pad with "off" */
                d->run = 1;
                d->val = 0;
            }
        }
        out[i] = d->val;
        d->run--;
    }
    d->left -= n;
    return n;
}

bool img_rle_complete(const img_rle_t *d)
{
    return d->left == 0 && d->run == 0 && d->p == d->end && !d->error;
}

bool img_rle_verify(const img_t *img)
{
    if (!img->rle || img->w == 0 || img->h == 0) {
        return false;
    }
    img_rle_t d;
    img_rle_init(&d, img);
    uint8_t buf[64];
    uint32_t crc = 0;
    while (d.left) {
        uint32_t got = img_rle_read(&d, buf, sizeof(buf));
        crc = crc32_update(crc, buf, got);
    }
    return img_rle_complete(&d) && crc == img->crc32;
}
