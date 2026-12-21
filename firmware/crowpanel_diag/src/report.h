#ifndef REPORT_H
#define REPORT_H
/* Report / export generation. Text is produced in bounded chunks so exports
 * can be written to SD step by step without blocking the UI. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    RPT_REPORT_TXT = 0,
    RPT_ADC_SAMPLES_CSV,
    RPT_ADC_SUMMARY_CSV,
    RPT_ADC_CAL_JSON,
    RPT_COUNT
} rpt_kind_t;

typedef struct {
    rpt_kind_t kind;
    uint32_t row;
    uint32_t t_hi, t_last; /* timestamp unwrapping for the sample log */
    size_t text_len, text_pos;
    bool done;
} rpt_cursor_t;

const char *report_filename(rpt_kind_t k);
void report_begin(rpt_cursor_t *c, rpt_kind_t k);
/* Fills buf with the next chunk; returns 0 when the file is complete. */
size_t report_next(rpt_cursor_t *c, char *buf, size_t cap);
void report_print_stdout(bool full);
#endif
