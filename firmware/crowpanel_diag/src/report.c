#include "report.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "build_info.h"
#include "config.h"
#include "core/adkey.h"
#include "core/results.h"
#include "hal/adc_sampler.h"
#include "hal/spi_bus.h"
#include "hal/sysinfo.h"
#include "ui/app.h"
#include "ui/page_adkey.h"
#include "ui/touch_input.h"

static char s_text[8192];
static size_t s_len;

static void tp(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void tp(const char *fmt, ...)
{
    if (s_len + 1 >= sizeof(s_text)) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(s_text + s_len, sizeof(s_text) - s_len, fmt, ap);
    va_end(ap);
    if (n > 0) {
        s_len += (size_t)n;
        if (s_len >= sizeof(s_text)) s_len = sizeof(s_text) - 1;
    }
}

const char *report_filename(rpt_kind_t k)
{
    switch (k) {
    case RPT_REPORT_TXT: return "diagnostic_report.txt";
    case RPT_ADC_SAMPLES_CSV: return "adc_samples.csv";
    case RPT_ADC_SUMMARY_CSV: return "adc_summary.csv";
    case RPT_ADC_CAL_JSON: return "adc_calibration.json";
    default: return "unknown";
    }
}

static void build_report(bool full)
{
    s_len = 0;
    s_text[0] = '\0';
    const sysinfo_t *si = sysinfo_get();
    adcs_stats_t as;
    adcs_get_stats(&as);
    const loop_stats_t *ls = app_loop_stats();
    const touch_cal_t *tc = tin_cal();
    const adk_cal_t *ac = adk_rt_cal();
    tp("MESHBOY-DIAG diagnostic report (schema meshboy.diag.report v1)\n");
    tp("NOTE: values below are produced by the firmware on this unit. No RTC is fitted:\n"
       "      times are uptime in ms since this boot.\n\n");
    tp("build_id: %s\nlang: %s\nsource_sha256: %s\nsdk: %s\ncompiler: %s (%s)\n", BUILD_ID,
       BUILD_LANG, BUILD_SRC_SHA256, BUILD_SDK, BUILD_COMPILER, BUILD_TYPE);
    tp("board: CrowPanel Pico HMI 3.5 DIS01135P (RP2040), unique_id %s\n", si->board_id);
    tp("flash_jedec: %02X %02X %02X (%s, %lu bytes by JEDEC code; firmware assumes 2097152)\n",
       si->jedec[0], si->jedec[1], si->jedec[2], sysinfo_flash_vendor(),
       (unsigned long)si->flash_bytes_jedec);
    tp("uptime_ms: %lu\nboot_count: %lu\nreset_cause: %s\n", (unsigned long)app_uptime_ms(),
       (unsigned long)si->boot_count, sysinfo_reset_cause());
    tp("spi_hz: lcd %lu touch %lu sd_init %lu sd_fast %lu\n", (unsigned long)bus_actual_hz(BUS_LCD),
       (unsigned long)bus_actual_hz(BUS_TOUCH), (unsigned long)bus_actual_hz(BUS_SD_SLOW),
       (unsigned long)bus_actual_hz(BUS_SD_FAST));
    tp("touch_calibration: %s; x=%.5f*rx%+.5f*ry%+.2f y=%.5f*rx%+.5f*ry%+.2f; "
       "rms %.2f px, leave-one-out max %.2f px; z_threshold %u\n",
       tin_cal_state_name(), (double)tc->m.a, (double)tc->m.b, (double)tc->m.c, (double)tc->m.d,
       (double)tc->m.e, (double)tc->m.f, (double)tc->rms_err_px, (double)tc->max_err_px,
       tc->z_threshold);
    tp("adkey_calibration: %s; crc32 0x%08lX\n", adk_rt_cal_state_name(),
       (unsigned long)adk_cal_crc(ac));
    tp("sd: %s; last error: %s\n", app_sd_state_str(), app_sd_last_error());
    tp("adc: rate %lu Hz, total %lu, dropped %lu, late %lu, missed_periods %lu, interval "
       "%lu..%lu us\n",
       (unsigned long)as.rate_hz, (unsigned long)as.total, (unsigned long)as.dropped,
       (unsigned long)as.late, (unsigned long)as.missed_periods,
       (unsigned long)as.min_interval_us, (unsigned long)as.max_interval_us);
    tp("loop: count %lu, max %lu us (ever %lu us); bus conflicts %lu\n",
       (unsigned long)ls->loops, (unsigned long)ls->max_loop_us,
       (unsigned long)ls->max_loop_us_ever, (unsigned long)bus_conflicts());
    tp("memory: static %lu B, heap used %lu B, stack high-water %lu of %lu B\n",
       (unsigned long)sysinfo_static_ram(), (unsigned long)sysinfo_heap_used(),
       (unsigned long)sysinfo_stack_used(), (unsigned long)si->stack_total);
    tp("\nRESULTS (status | test | reason | detail)\n");
    for (int i = 0; i < T_COUNT; i++) {
        const test_result_t *r = results_get((test_id_t)i);
        tp("%-8s | %-22s | %s | %s\n", results_status_name(r->st), results_test_name((test_id_t)i),
           r->reason, r->detail);
    }
    int km = app_keyboard_mismatch();
    tp("\nkeyboard_reference: \"%s\"\nkeyboard_entered: \"%s\"\nkeyboard_first_mismatch: %s%d\n",
       CFG_KBD_REFERENCE, app_keyboard_text(), km == -2 ? "not run " : "", km);
    tp("adkey_interference: %s\n", adk_rt_interference_summary());
    const adk_validation_t *v = adk_rt_validation();
    if (v->n_prompts) {
        static const char *const ph[] = {"idle", "prompting", "wait-release", "hands-off", "done"};
        tp("adkey_validation: per_key %u, phase %s, extra %u, released_extra %u, unknown %u\n",
           v->per_key, (unsigned)v->phase < 5 ? ph[v->phase] : "?", v->extra_events,
           v->released_extra, v->unknown_faults);
        tp("confusion (rows=true K1..K5, cols=pred K1..K5,MISS):\n");
        for (int t = 1; t < ADK_NSTATES; t++) {
            tp("  %-6s %3u %3u %3u %3u %3u %3u\n", adk_state_label(ac, (uint8_t)t),
               v->confusion[t][1], v->confusion[t][2], v->confusion[t][3], v->confusion[t][4],
               v->confusion[t][5], v->confusion[t][ADKV_COL_MISS]);
        }
    }
    {
        static char ccfg[1536];
        adk_cal_to_c(ac, ccfg, sizeof(ccfg));
        tp("\nadkey_c_config:\n%s\n", ccfg);
    }
    tp("adkey_log: %lu samples, %lu not logged (log full)\n", (unsigned long)adk_rt_log_count(),
       (unsigned long)adk_rt_log_dropped());
    if (full) {
        const char *notes = app_notes();
        if (notes[0]) tp("\nNOTES\n%s", notes);
    }
}

void report_begin(rpt_cursor_t *c, rpt_kind_t k)
{
    memset(c, 0, sizeof(*c));
    c->kind = k;
    if (k == RPT_REPORT_TXT) {
        build_report(true);
        c->text_len = s_len;
    } else if (k == RPT_ADC_CAL_JSON) {
        const adk_cal_t *cal = adk_rt_cal();
        s_len = adk_cal_to_json(cal, adk_cal_crc(cal), s_text, sizeof(s_text));
        c->text_len = s_len;
    }
}

static const char *st_name(const adk_cal_t *cal, uint8_t s)
{
    if (s == ADK_NONE) return "NONE";
    return adk_state_label(cal, s);
}

size_t report_next(rpt_cursor_t *c, char *buf, size_t cap)
{
    if (c->done || cap < 160) return 0;
    size_t n = 0;
    switch (c->kind) {
    case RPT_REPORT_TXT:
    case RPT_ADC_CAL_JSON: {
        size_t left = c->text_len - c->text_pos;
        n = left < cap ? left : cap;
        memcpy(buf, s_text + c->text_pos, n);
        c->text_pos += n;
        if (c->text_pos >= c->text_len) c->done = true;
        return n;
    }
    case RPT_ADC_SAMPLES_CSV: {
        const adk_cal_t *cal = adk_rt_cal();
        if (c->row == 0) {
            n += (size_t)snprintf(buf, cap,
                                  "# units: timestamp_us = microseconds since boot (unwrapped); "
                                  "codes = 12-bit ADC 0..4095 integers\n"
                                  "timestamp_us,channel,prompted_state,raw_code,filtered_code,"
                                  "predicted_state,capture_id\n");
        }
        while (n + 96 < cap) {
            const adk_log_t *e = adk_rt_log_get(c->row);
            if (!e) {
                c->done = true;
                break;
            }
            if (c->row > 0 && e->t_us < c->t_last) c->t_hi++;
            c->t_last = e->t_us;
            unsigned long long t = ((unsigned long long)c->t_hi << 32) | e->t_us;
            char cap_id[8];
            if (e->capture == 0xFF) strcpy(cap_id, "");
            else snprintf(cap_id, sizeof(cap_id), "%u", e->capture);
            n += (size_t)snprintf(buf + n, cap - n, "%llu,%u,%s,%u,%u,%s,%s\n", t, e->ch,
                                  st_name(cal, e->prompted), e->raw, e->filt,
                                  st_name(cal, e->predicted), cap_id);
            c->row++;
        }
        return n;
    }
    case RPT_ADC_SUMMARY_CSV: {
        const adk_cal_t *cal = adk_rt_cal();
        if (c->row == 0) {
            n += (size_t)snprintf(buf, cap,
                                  "# statistics per accepted capture; codes = 12-bit ADC; "
                                  "mean/median/std 0.01 precision; p01/p99 nearest-rank\n"
                                  "set,module_channel,gpio,state,label,capture_id,n,min,max,mean,"
                                  "median,std,p01,p99,clip\n");
        }
        /* rows 0..29: calibration set, 30..35: compare set */
        while (n + 160 < cap && !c->done) {
            uint32_t r = c->row;
            const adk_capture_set_t *cs = (r < 30) ? adk_rt_captures() : adk_rt_compare_captures();
            uint32_t rr = (r < 30) ? r : r - 30;
            uint8_t s = (uint8_t)(rr / ADK_MAX_CAPS), k = (uint8_t)(rr % ADK_MAX_CAPS);
            if (r >= 30 + ADK_NSTATES * ADK_MAX_CAPS) {
                c->done = true;
                break;
            }
            c->row++;
            if (s >= ADK_NSTATES || k >= cs->n[s]) continue;
            const stats_summary_t *x = &cs->s[s][k];
            n += (size_t)snprintf(buf + n, cap - n,
                                  "%s,ADC%u,%u,%u,%s,%u,%lu,%u,%u,%.2f,%.2f,%.2f,%u,%u,%lu\n",
                                  r < 30 ? "calibration" : "compare", adk_rt_channel(),
                                  cal->gpio ? cal->gpio : 26, s, adk_state_label(cal, s),
                                  cs->capture_id[s][k], (unsigned long)x->n, x->min, x->max,
                                  (double)x->mean, (double)x->median, (double)x->std, x->p01,
                                  x->p99, (unsigned long)x->clip);
        }
        return n;
    }
    default:
        c->done = true;
        return 0;
    }
}

void report_print_stdout(bool full)
{
    build_report(full);
    fwrite(s_text, 1, s_len, stdout);
    fflush(stdout);
}
