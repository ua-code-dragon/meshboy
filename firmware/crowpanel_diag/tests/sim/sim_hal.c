/* Host simulation of the HAL used by the UI layer. SIMULATION ONLY: nothing
 * here represents measured hardware behaviour. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "hal/adc_sampler.h"
#include "hal/fs.h"
#include "hal/lcd_ili9488.h"
#include "hal/outputs.h"
#include "hal/persist.h"
#include "hal/sd_spi.h"
#include "hal/spi_bus.h"
#include "hal/sysinfo.h"
#include "hal/touch_xpt2046.h"
#include "pico/stdlib.h"

uint64_t g_sim_time_us = 1000000;

/* ---------------------------------------------------------------- LCD */
uint8_t g_fb[LCD_H][LCD_W][3];
static int w_x, w_y, w_w, w_h, w_pos;
uint64_t g_lcd_bytes;

void lcd_init(void) {}
void lcd_display_on(int on) { (void)on; }
void lcd_invert(int on) { (void)on; }
uint32_t lcd_spi_hz(void) { return 62500000; }

void lcd_begin_window(int x, int y, int w, int h)
{
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > LCD_W || y + h > LCD_H) {
        fprintf(stderr, "SIM ERROR: window out of range %d,%d %dx%d\n", x, y, w, h);
        abort();
    }
    w_x = x; w_y = y; w_w = w; w_h = h; w_pos = 0;
}

void lcd_push_bytes(const uint8_t *rgb, size_t len)
{
    if (len % 3) {
        fprintf(stderr, "SIM ERROR: push not multiple of 3\n");
        abort();
    }
    g_lcd_bytes += len;
    for (size_t i = 0; i < len; i += 3) {
        if (w_pos >= w_w * w_h) {
            fprintf(stderr, "SIM ERROR: pixel overflow of window %dx%d\n", w_w, w_h);
            abort();
        }
        int px = w_x + w_pos % w_w, py = w_y + w_pos / w_w;
        memcpy(g_fb[py][px], rgb + i, 3);
        w_pos++;
    }
}

void lcd_end(void) {}

void lcd_fill_rect_rgb(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    if (w <= 0 || h <= 0) return;
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++) {
            g_fb[yy][xx][0] = r; g_fb[yy][xx][1] = g; g_fb[yy][xx][2] = b;
        }
    g_lcd_bytes += (uint64_t)w * h * 3;
}

void lcd_fill_rect(int x, int y, int w, int h, uint16_t c)
{
    uint8_t p[3];
    lcd_565_to_rgb(c, p);
    lcd_fill_rect_rgb(x, y, w, h, p[0], p[1], p[2]);
}

void lcd_fill_screen(uint16_t c) { lcd_fill_rect(0, 0, LCD_W, LCD_H, c); }

void lcd_pixel(int x, int y, uint16_t c)
{
    if (x < 0 || y < 0 || x >= LCD_W || y >= LCD_H) return;
    lcd_565_to_rgb(c, g_fb[y][x]);
}

void sim_dump_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", LCD_W, LCD_H);
    fwrite(g_fb, 1, sizeof(g_fb), f);
    fclose(f);
}

/* ---------------------------------------------------------------- bus */
void bus_init(void) {}
void bus_acquire(bus_dev_t d) { (void)d; }
void bus_release(bus_dev_t d) { (void)d; }
uint32_t bus_actual_hz(bus_dev_t d)
{
    static const uint32_t hz[] = {62500000, 1953125, 390625, 12500000};
    return d < BUS_NDEV ? hz[d] : 0;
}
uint32_t bus_conflicts(void) { return 0; }

/* -------------------------------------------------------------- touch */
bool g_touch_down;
uint16_t g_touch_rx, g_touch_ry;
void touch_init(void) {}
bool touch_penirq_low(void) { return g_touch_down; }
uint16_t touch_read_z(void) { return g_touch_down ? 900 : 0; }
void touch_read(touch_raw_t *o, uint16_t thr, uint16_t spread)
{
    (void)spread;
    o->penirq_low = g_touch_down;
    o->z = touch_read_z();
    o->pressed = o->z > thr;
    o->x = g_touch_rx;
    o->y = g_touch_ry;
    o->spread = 2;
}

/* ------------------------------------------------------- SD: no card */
int sd_init(void) { return SD_ERR_NO_RESPONSE; }
void sd_early_park(void) {}
void sd_deinit(void) {}
bool sd_ready(void) { return false; }
int sd_read_blocks(uint32_t a, uint8_t *b, uint32_t c) { (void)a; (void)b; (void)c; return SD_ERR_NOT_INIT; }
int sd_write_blocks(uint32_t a, const uint8_t *b, uint32_t c) { (void)a; (void)b; (void)c; return SD_ERR_NOT_INIT; }
int sd_sync(void) { return SD_ERR_NOT_INIT; }
uint32_t sd_sector_count(void) { return 0; }
sd_type_t sd_type(void) { return SD_TYPE_NONE; }
const char *sd_type_name(sd_type_t t) { (void)t; return "none"; }
const char *sd_err_name(int e) { return e == SD_ERR_NO_RESPONSE ? "NO CARD (CMD0 no response)" : "err"; }
int sd_last_error(void) { return SD_ERR_NO_RESPONSE; }
uint32_t sd_error_count(void) { return 0; }

int fs_mount(void) { return 3; /* FR_NOT_READY */ }
int fs_unmount(void) { return 0; }
int fs_remount(void) { return 3; }
bool fs_mounted(void) { return false; }
int fs_info(fs_info_t *o) { memset(o, 0, sizeof(*o)); return 3; }
const char *fs_type_name(uint8_t t) { (void)t; return "?"; }
const char *fs_err_name(int rc) { return rc == 3 ? "NOT_READY" : "ERR"; }
int fs_mkdir_p(const char *p) { (void)p; return 3; }
bool fs_exists(const char *p) { (void)p; return false; }
int fs_open(int h, const char *p, const char *m) { (void)h; (void)p; (void)m; return 3; }
int fs_write(int h, const void *b, uint32_t n, uint32_t *w) { (void)h; (void)b; (void)n; *w = 0; return 3; }
int fs_read(int h, void *b, uint32_t n, uint32_t *g) { (void)h; (void)b; (void)n; *g = 0; return 3; }
int fs_sync(int h) { (void)h; return 3; }
int fs_close(int h) { (void)h; return 0; }
int fs_size(int h, uint32_t *s) { (void)h; *s = 0; return 3; }
int fs_unlink(const char *p) { (void)p; return 3; }
int fs_opendir(const char *p) { (void)p; return 3; }
int fs_readdir(char *n, uint32_t c, bool *d, uint32_t *s) { (void)c; (void)d; (void)s; n[0] = 0; return 0; }
int fs_closedir(void) { return 0; }

/* ------------------------------------------------- persist: RAM slots */
#include "core/crc32.h"
static struct { int used; uint32_t magic; uint16_t ver; uint32_t size; uint8_t data[4096]; } s_slot[4];
uint32_t g_flash_writes;
persist_status_t persist_load(persist_slot_t sl, uint32_t magic, uint16_t version, void *out,
                              size_t size, uint32_t *seq)
{
    if (!s_slot[sl].used) return PERSIST_EMPTY;
    if (s_slot[sl].magic != magic || s_slot[sl].size != size) return PERSIST_CORRUPT;
    if (s_slot[sl].ver != version) return PERSIST_WRONG_VERSION;
    memcpy(out, s_slot[sl].data, size);
    if (seq) *seq = 1;
    return PERSIST_OK;
}
persist_status_t persist_save(persist_slot_t sl, uint32_t magic, uint16_t version,
                              const void *data, size_t size)
{
    s_slot[sl].used = 1;
    s_slot[sl].magic = magic;
    s_slot[sl].ver = version;
    s_slot[sl].size = (uint32_t)size;
    memcpy(s_slot[sl].data, data, size);
    g_flash_writes++;
    return PERSIST_OK;
}
persist_status_t persist_erase(persist_slot_t sl) { s_slot[sl].used = 0; return PERSIST_OK; }
const char *persist_status_name(persist_status_t s) { return s == PERSIST_OK ? "OK" : "other"; }
uint32_t persist_slot_offset(persist_slot_t sl) { return 0x200000 - (sl + 1) * 4096; }

/* ------------------------------------------------------------ sysinfo */
static sysinfo_t s_si = {{0xEF, 0x40, 0x16}, 4u << 20, "E6614103E7000000", 1, 0, 0, 0, 0, 1, 0, 8192, 100000};
void sysinfo_early(void) {}
void sysinfo_read_flash_id(void) {}
const sysinfo_t *sysinfo_get(void) { return &s_si; }
const char *sysinfo_reset_cause(void) { return "power-on/brown-out (SIM)"; }
uint32_t sysinfo_stack_used(void) { return 1234; }
uint32_t sysinfo_heap_used(void) { return 0; }
uint32_t sysinfo_static_ram(void) { return 164056; }
void sysinfo_set_soak_flag(bool r) { (void)r; }
const char *sysinfo_flash_vendor(void) { return "Winbond (SIM)"; }

/* ------------------------------------------------------------ outputs */
void outputs_early_safe(void) {}
void backlight_init(void) {}
static uint8_t s_bl = 100;
void backlight_set_pct(uint8_t p) { s_bl = p; }
uint8_t backlight_get_pct(void) { return s_bl; }
void buzzer_init(void) {}
void buzzer_beep(uint32_t f, uint32_t ms) { (void)f; (void)ms; }
void buzzer_service(void) {}
bool buzzer_active(void) { return false; }

/* --------------------------------------------- ADC: SIMULATED AD KEY */
/* SIMULATED module codes (not measurements): released deliberately not max */
int g_adk_key; /* 0 = released, 1..5 pressed */
static const int k_sim_center[6] = {3720, 12, 690, 1410, 2090, 2770};
static uint64_t s_last_t;
static uint32_t s_rng = 99, s_total;
static bool s_run;
void adcs_init(void) {}
bool adcs_start(uint32_t hz) { (void)hz; s_run = true; s_last_t = g_sim_time_us; return true; }
void adcs_stop(void) { s_run = false; }
bool adcs_running(void) { return s_run; }
bool adcs_pop(adc_sample_t *s)
{
    if (!s_run || g_sim_time_us < s_last_t + 5000) return false;
    s_last_t += 5000;
    s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5;
    int v = k_sim_center[g_adk_key] + (int)(s_rng % 9) - 4;
    if (v < 0) v = 0;
    if (v > 4095) v = 4095;
    s->t_us = s_last_t;
    s->raw[0] = (uint16_t)v;
    s->raw[1] = 0;
    s_total++;
    return true;
}
uint32_t adcs_pending(void) { return 0; }
void adcs_get_stats(adcs_stats_t *st) { memset(st, 0, sizeof(*st)); st->rate_hz = 200; st->total = s_total; st->min_interval_us = 5000; st->max_interval_us = 5000; }
void adcs_reset_stats(void) {}
uint16_t adcs_vbat_raw(void) { return 2600; }
uint16_t adcs_temp_raw(void) { return 876; }
bool adcs_ch1_enabled(void) { return false; }
