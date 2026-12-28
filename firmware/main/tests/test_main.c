#include <stdbool.h>
#include "../../crowpanel_diag/tests/testfw.h"
int g_fail = 0, g_checks = 0;
unsigned ck_core(void);
unsigned ck_core(void) { return 0; }
void suite_wire(void);
void suite_keys(void);
void suite_chat(void);
void suite_checkers(void);
void suite_link(void);
void suite_comm(void);
void suite_pair(void);
void suite_dots(void);
void suite_bricks(void);
static const struct { const char *name; void (*fn)(void); } k_suites[] = {
    {"wire", suite_wire}, {"keys", suite_keys}, {"chat", suite_chat}, {"checkers", suite_checkers},
    {"link", suite_link}, {"comm", suite_comm}, {"pair", suite_pair}, {"dots", suite_dots},
    {"bricks", suite_bricks},
};
/* host_tests [suite...]: without arguments all suites run one after another */
int main(int argc, char **argv)
{
    for (unsigned i = 0; i < sizeof(k_suites) / sizeof(k_suites[0]); i++) {
        bool run = argc < 2;
        for (int a = 1; a < argc; a++) run |= !strcmp(argv[a], k_suites[i].name);
        if (run) k_suites[i].fn();
    }
    printf("%s: %d checks, %d failures\n", argc > 1 ? argv[1] : "all", g_checks, g_fail);
    return g_fail || !g_checks ? 1 : 0;
}
