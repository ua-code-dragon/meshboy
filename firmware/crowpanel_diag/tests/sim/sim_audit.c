/* See sim_audit.h. Part of both UI simulations. */
#define SIM_AUDIT_IMPL
#include "sim_audit.h"
#undef snprintf
#undef vsnprintf
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "core/utf8.h"
#include "gfx/gfx.h"
#include "lang/lang.h"

#define MAXREC 400

typedef struct {
    char what[16];
    char where[48];
    char text[200];
    int a, b, n;
} rec_t;
static rec_t s_rec[MAXREC];
static int s_nrec, s_lost;

static void note(const char *what, const char *where, const char *text, int a, int b)
{
    /* one record per kind and place: the text shown is the widest seen */
    for (int i = 0; i < s_nrec; i++) {
        rec_t *r = &s_rec[i];
        if (!strcmp(r->what, what) && !strcmp(r->where, where)) {
            r->n++;
            if (a > r->a) {
                snprintf(r->text, sizeof r->text, "%s", text);
                utf8_trim_partial(r->text);
                r->a = a;
                r->b = b;
            }
            return;
        }
    }
    if (s_nrec == MAXREC) {
        s_lost++;
        return;
    }
    rec_t *r = &s_rec[s_nrec++];
    snprintf(r->what, sizeof r->what, "%s", what);
    snprintf(r->where, sizeof r->where, "%s", where);
    snprintf(r->text, sizeof r->text, "%s", text);
    utf8_trim_partial(r->text);
    r->a = a;
    r->b = b;
    r->n = 1;
}

/* ------------------------------------------------- formatted text cut short */
static void check_cut(const char *file, int line, char *buf, size_t n, int need, const char *full)
{
    if (n == 0 || buf == NULL || need < 0 || (size_t)need < n) return;
    const char *f = strrchr(file, '/');
    char where[48];
    snprintf(where, sizeof where, "%s:%d", f ? f + 1 : file, line);
    note("cut", where, full, need, (int)n - 1);
}

int sim_vsnprintf(const char *file, int line, char *buf, size_t n, const char *fmt, va_list ap)
{
    static char full[4096];
    va_list a2;
    va_copy(a2, ap);
    int need = vsnprintf(full, sizeof full, fmt, a2);
    va_end(a2);
    int r = vsnprintf(buf, n, fmt, ap);
    check_cut(file, line, buf, n, need, full);
    return r;
}

int sim_snprintf(const char *file, int line, char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = sim_vsnprintf(file, line, buf, n, fmt, ap);
    va_end(ap);
    return r;
}

/* ----------------------------------------------------------- drawn text */
static bool s_data; /* gfx_audit_data(): code or file names are drawn */
void gfx_audit_data(bool on)
{
    s_data = on;
}

#ifdef MB_LANG_UK
/* Latin words that belong on a Ukrainian screen: names, units, pins, terms.
 * Words with digits, "_", "/" or an inner "." (GP26, EU_868, /PBDIAG,
 * WIRING.md) count as technical and are not looked up. */
static const char *const k_latin_ok[] = {
    /* names and the project */
    "MESHBOY", "Meshboy", "DIAG", "EPICS", "in", "IEEE", "ee", "kpi", "ua", "CrowPanel", "Pico",
    "Meshtastic", "ThinkNode", "LoRa", "Winbond", "JEDEC",
    /* parts, buses, signals, pins */
    "AD", "KEY", "SD", "SDHC", "SDXC", "USB", "UART", "SPI", "ADC", "PWM", "GP", "GPIO", "GND",
    "RX", "TX", "VCC", "BOOTSEL", "RESET", "BOOT", "RUN", "LCD", "MADCTL", "PENIRQ", "XPT",
    "ILI", "Serial", "PSK", "ID", "CRC", "FAT", "exFAT", "RPI", "UTC", "CMD", "ACMD",
    /* units */
    "Hz", "kHz", "MHz", "ms", "us", "dB", "dBm", "SNR", "RSSI", "mV", "KB", "MB", "kB", "px", "fps",
    /* language codes, the simulation's build strings, commands */
    "uk", "en", "SIM", "sim", "pico-sdk", "host", "cc", "touch-cal", "make", "radio-setup", "PORT",
    /* formula variables on the touch page */
    "rx", "ry",
    NULL};

static bool latin_ok(const char *w, size_t n)
{
    for (int i = 0; k_latin_ok[i]; i++) {
        if (strlen(k_latin_ok[i]) == n && !strncmp(k_latin_ok[i], w, n)) return true;
    }
    return false;
}

static bool is_latin(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static bool is_word(char c)
{
    return is_latin(c) || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '/' || c == '-';
}

/* true when s has an English-looking word: two or more Latin letters that are
 * not a known name and not technical */
static bool has_english(const char *s)
{
    for (const char *p = s; *p;) {
        if (!is_word(*p)) {
            p++;
            continue;
        }
        const char *q = p;
        while (*q && is_word(*q)) q++;
        const char *e = q;
        while (e > p && (e[-1] == '.' || e[-1] == '-')) e--; /* a full stop or dash after it */
        bool tech = false;
        int letters = 0;
        for (const char *c = p; c < e; c++) {
            if ((*c >= '0' && *c <= '9') || *c == '_' || *c == '/' || (*c == '.' && c + 1 < e)) tech = true;
            if (is_latin(*c)) letters++;
        }
        bool hex = true; /* bytes such as EF or DF */
        for (const char *c = p; c < e; c++) hex = hex && ((*c >= 'A' && *c <= 'F') || (*c >= '0' && *c <= '9'));
        if (!tech && !hex && letters >= 2 && !latin_ok(p, (size_t)(e - p))) {
            /* a hyphenated word may be made of known parts */
            for (const char *a = p; a < e;) {
                const char *b = a;
                while (b < e && *b != '-') b++;
                int n = 0;
                for (const char *c = a; c < b; c++) n += is_latin(*c);
                if (n >= 2 && !latin_ok(a, (size_t)(b - a))) return true;
                a = b + 1;
            }
        }
        p = q;
    }
    return false;
}
#endif

void gfx_audit_text(const char *s, int x, int y, int scale, int width, int room)
{
    char where[48];
    snprintf(where, sizeof where, "%d,%d", x, y);
    if (width > room) {
        /* spaces at the end do not show */
        char t[256];
        snprintf(t, sizeof t, "%s", s);
        size_t n = strlen(t);
        while (n && t[n - 1] == ' ') t[--n] = '\0';
        width = gfx_text_width(t, scale);
    }
    if (width > room) note("clipped", where, s, width, room);
    if (y < 0 || y + FONT_H * scale > LCD_H) note("off-screen", where, s, y, LCD_H);
    if (!utf8_validate(s, strlen(s))) note("bad-utf8", where, s, 0, 0);
    else if (gfx_missing_glyphs(s)) note("no-glyph", where, s, gfx_missing_glyphs(s), 0);
#ifdef MB_LANG_UK
    if (!s_data && has_english(s)) note("english?", where, s, 0, 0);
#endif
}

int sim_audit_report(void)
{
    int problems = 0;
    for (int i = 0; i < s_nrec; i++) {
        const rec_t *r = &s_rec[i];
        problems++;
        if (!strcmp(r->what, "clipped")) {
            printf("TEXT clipped   at %-9s %3d px, room %3d px: \"%s\"\n", r->where, r->a, r->b, r->text);
        } else if (!strcmp(r->what, "cut")) {
            printf("TEXT cut       at %-22s needs %d bytes, has %d: \"%s\"\n", r->where, r->a, r->b, r->text);
        } else {
            printf("TEXT %-9s at %-9s \"%s\"\n", r->what, r->where, r->text);
        }
    }
    if (s_lost) printf("TEXT ... and %d more\n", s_lost);
    printf("text audit (%s): %d problems\n", LANG_CODE, problems + s_lost);
    return problems + s_lost;
}
