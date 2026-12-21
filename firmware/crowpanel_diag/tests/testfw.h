#ifndef TESTFW_H
#define TESTFW_H
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int g_fail, g_checks;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; \
    printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ_INT(a, b) do { long long _a = (long long)(a), _b = (long long)(b); g_checks++; \
    if (_a != _b) { g_fail++; printf("  FAIL %s:%d: %s == %s (%lld vs %lld)\n", \
    __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)
#define CHECK_NEAR(a, b, tol) do { double _a = (a), _b = (b); g_checks++; \
    if (fabs(_a - _b) > (tol)) { g_fail++; printf("  FAIL %s:%d: %s ~= %s (%g vs %g)\n", \
    __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)
#define RUN(fn) do { printf("- %s\n", #fn); fn(); } while (0)
#endif
