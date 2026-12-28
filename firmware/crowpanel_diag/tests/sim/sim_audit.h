#ifndef SIM_AUDIT_H
#define SIM_AUDIT_H
/*
 * Forced into every file of the UI simulations (cc -include sim_audit.h).
 * Watches the text on the simulated screen: text wider than its room or off
 * the screen, letters the font does not have or cut in half, formatted text
 * cut short by its buffer (snprintf/vsnprintf), and, in a translated build,
 * English words left on the screen. sim_audit_report() lists what it saw.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

int sim_snprintf(const char *file, int line, char *buf, size_t n, const char *fmt, ...)
    __attribute__((format(printf, 5, 6)));
int sim_vsnprintf(const char *file, int line, char *buf, size_t n, const char *fmt, va_list ap)
    __attribute__((format(printf, 5, 0)));
/* Prints the findings; returns how many problems there were. */
int sim_audit_report(void);

#ifndef SIM_AUDIT_IMPL
#undef snprintf
#undef vsnprintf
#define snprintf(b, n, ...) sim_snprintf(__FILE__, __LINE__, b, n, __VA_ARGS__)
#define vsnprintf(b, n, f, a) sim_vsnprintf(__FILE__, __LINE__, b, n, f, a)
#endif
#endif
