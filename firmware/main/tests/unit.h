#ifndef UNIT_H
#define UNIT_H
/* Two or three complete devices (communicator + paired session + checkers and
 * dots) on a simulated radio channel, in simulated time. */
#include "../../crowpanel_diag/tests/testfw.h"
#include "core/ckpair.h"
#include "core/comm.h"
#include "core/dtpair.h"
#include "core/gpair.h"
#include "core/settings.h"
#include "fakeradio.h"

typedef struct {
    comm_t c;       /* first: comm callbacks receive this address */
    fradio_t radio;
    gpair_t gp;
    ckpair_t ck;
    dtpair_t dt;
    gp_rules_t rules, dt_rules;
    const gp_rules_t *table[3];
    int events[16];
    int chats;
} unit_t;

extern fr_air_t g_air;
extern uint32_t g_now;
void unit_reset(int n, int loss, int dup, uint32_t seed);
unit_t *unit(int i);
void unit_restart(int i);              /* the CrowPanel loses its RAM */
void run_ms(uint32_t ms);
bool run_until(bool (*cond)(void), uint32_t max_ms);
extern const uint32_t NODE[3];
#endif
