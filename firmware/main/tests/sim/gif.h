#ifndef SIM_GIF_H
#define SIM_GIF_H
/*
 * Small animated GIF writer for docs_screens.c. No colour is changed: the
 * screens use fewer than 256 colours, and more than that is an error. Each
 * frame holds only the rectangle that changed, with the unchanged pixels in it
 * transparent. Frames are kept in memory until gif_save().
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int w, h, n, cap, ncol;
    uint8_t col[256][3];
    uint8_t **px;              /* one colour index per pixel */
    uint32_t *ms;
} gif_t;

static void gif_begin(gif_t *g, int w, int h)
{
    memset(g, 0, sizeof(*g));
    g->w = w;
    g->h = h;
}

static uint8_t gif_colour(gif_t *g, const uint8_t *rgb)
{
    static int last;           /* neighbours mostly have the same colour */
    if (last < g->ncol && !memcmp(g->col[last], rgb, 3)) return (uint8_t)last;
    for (int i = 0; i < g->ncol; i++)
        if (!memcmp(g->col[i], rgb, 3)) return (uint8_t)(last = i);
    if (g->ncol == 255) {      /* one index is left for "transparent" */
        fprintf(stderr, "GIF: more than 255 colours\n");
        exit(1);
    }
    memcpy(g->col[g->ncol], rgb, 3);
    return (uint8_t)(last = g->ncol++);
}

/* A frame like the one before only makes that one longer. */
static void gif_frame(gif_t *g, const uint8_t *rgb, uint32_t ms)
{
    size_t size = (size_t)(g->w * g->h);
    uint8_t *p = malloc(size);
    for (size_t i = 0; i < size; i++) p[i] = gif_colour(g, rgb + 3 * i);
    if (g->n && !memcmp(g->px[g->n - 1], p, size)) {
        g->ms[g->n - 1] += ms;
        free(p);
        return;
    }
    if (g->n == g->cap) {
        g->cap = g->cap ? 2 * g->cap : 64;
        g->px = realloc(g->px, (size_t)g->cap * sizeof(*g->px));
        g->ms = realloc(g->ms, (size_t)g->cap * sizeof(*g->ms));
    }
    g->px[g->n] = p;
    g->ms[g->n++] = ms;
}

/* ---- LZW */
typedef struct {
    FILE *f;
    uint32_t bits;
    int nbits, nblock;
    uint8_t block[255];
} gif_bits_t;

static void gif_flush(gif_bits_t *b)
{
    if (!b->nblock) return;
    fputc(b->nblock, b->f);
    fwrite(b->block, 1, (size_t)b->nblock, b->f);
    b->nblock = 0;
}

static void gif_put(gif_bits_t *b, int code, int size)
{
    b->bits |= (uint32_t)code << b->nbits;
    b->nbits += size;
    while (b->nbits >= 8) {
        b->block[b->nblock++] = (uint8_t)b->bits;
        if (b->nblock == 255) gif_flush(b);
        b->bits >>= 8;
        b->nbits -= 8;
    }
}

static void gif_lzw(FILE *f, const uint8_t *px, size_t n, int depth)
{
    static uint16_t next[4096][256];
    const int clear = 1 << depth;
    gif_bits_t b = {.f = f};
    int size = depth + 1, top = clear + 1, cur = px[0];
    fputc(depth, f);
    memset(next, 0, sizeof(next));
    gif_put(&b, clear, size);
    for (size_t i = 1; i < n; i++) {
        uint16_t *to = &next[cur][px[i]];
        if (*to) {
            cur = *to;
            continue;
        }
        gif_put(&b, cur, size);
        *to = (uint16_t)++top;
        if (top == 1 << size) size++;
        if (top == 4095) {     /* the table is full: start again */
            gif_put(&b, clear, 12);
            memset(next, 0, sizeof(next));
            size = depth + 1;
            top = clear + 1;
        }
        cur = px[i];
    }
    gif_put(&b, cur, size);
    gif_put(&b, clear + 1, size); /* end */
    if (b.nbits) gif_put(&b, 0, 8 - b.nbits);
    gif_flush(&b);
    fputc(0, f);
}

static void gif_u16(FILE *f, int v)
{
    fputc(v & 255, f);
    fputc(v >> 8, f);
}

/* Writes the file, frees the frames; returns the size of the file. */
static long gif_save(gif_t *g, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f || !g->n) {
        fprintf(stderr, "GIF: cannot write %s\n", path);
        exit(1);
    }
    int depth = 2;
    while (1 << depth < g->ncol + 1) depth++;
    const int none = g->ncol;  /* transparent */
    fputs("GIF89a", f);
    gif_u16(f, g->w);
    gif_u16(f, g->h);
    fputc(0x80 | 7 << 4 | (depth - 1), f);
    fputc(0, f);
    fputc(0, f);
    for (int i = 0; i < 1 << depth; i++) fwrite(g->col[i < g->ncol ? i : 0], 1, 3, f);
    fwrite("\x21\xFF\x0BNETSCAPE2.0\x03\x01\x00\x00\x00", 1, 19, f); /* for ever */
    uint8_t *part = malloc((size_t)(g->w * g->h));
    for (int k = 0; k < g->n; k++) {
        const uint8_t *p = g->px[k], *old = k ? g->px[k - 1] : NULL;
        int x0 = 0, y0 = 0, x1 = g->w - 1, y1 = g->h - 1;
        if (old) {
            x0 = g->w; y0 = g->h; x1 = y1 = 0;
            for (int y = 0; y < g->h; y++)
                for (int x = 0; x < g->w; x++)
                    if (p[y * g->w + x] != old[y * g->w + x]) {
                        if (x < x0) x0 = x;
                        if (x > x1) x1 = x;
                        if (y < y0) y0 = y;
                        y1 = y;
                    }
        }
        size_t n = 0;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                int i = y * g->w + x;
                part[n++] = old && old[i] == p[i] ? (uint8_t)none : p[i];
            }
        fwrite("\x21\xF9\x04", 1, 3, f);
        fputc(1 << 2 | (old ? 1 : 0), f); /* the picture stays under the next frame */
        gif_u16(f, (int)(g->ms[k] / 10));
        fputc(none, f);
        fputc(0, f);
        fputc(0x2C, f);
        gif_u16(f, x0);
        gif_u16(f, y0);
        gif_u16(f, x1 - x0 + 1);
        gif_u16(f, y1 - y0 + 1);
        fputc(0, f);
        gif_lzw(f, part, n, depth);
    }
    fputc(0x3B, f);
    long size = ftell(f);
    fclose(f);
    free(part);
    for (int k = 0; k < g->n; k++) free(g->px[k]);
    free(g->px);
    free(g->ms);
    return size;
}
#endif
