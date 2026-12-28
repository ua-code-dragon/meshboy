#ifndef GPAIR_H
#define GPAIR_H
/*
 * Paired game session over the communicator. Independent of the game: the
 * rules are reached through gp_rules_t. One session at a time, one message in
 * flight at a time, so messages cannot overtake each other.
 *
 *   host                         guest
 *   INVITE  ------------------->          addressed or to everyone
 *           <------------------- ACCEPT   the confirmation is the seat
 *           <------------------- START    the guest chooses the colour
 *           <------------------- MOVE 1   and goes first
 *   MOVE 2  ------------------->          ... until the end or CLOSE
 *
 * Recovery: a device that restarted answers "no such session". The other one
 * then sends the whole position (STATE) and the game goes on. The same happens
 * when the boards differ. A game left on purpose is never brought back.
 */
#include "comm.h"

#define GP_INVITES 4
#define GP_INVITE_MS 180000u     /* invitation lifetime on both sides */
#define GP_START_MS 300000u      /* host waits this long for START */
#define GP_RETRY_MS 60000u       /* first pause before an unanswered move is repeated */
#define GP_RETRIES 5
#define GP_DATA_MAX 64

typedef struct {
    uint8_t game, version;       /* MBG_*, rules version */
    const char *name;
    void *ctx;
    void (*begin)(void *ctx, uint8_t my_colour, bool i_start);
    bool (*peer_move)(void *ctx, const uint8_t *d, size_t len); /* false = not legal here */
    bool (*over)(void *ctx);
    size_t (*save)(void *ctx, uint8_t *out, size_t cap);
    bool (*load)(void *ctx, const uint8_t *in, size_t len, uint8_t my_colour);
} gp_rules_t;

typedef enum {
    GP_IDLE = 0,
    GP_INVITING,    /* host: waiting for someone to accept */
    GP_SEATING,     /* guest: ACCEPT sent */
    GP_CHOOSING,    /* guest: seat confirmed, choose the colour */
    GP_WAIT_START,  /* host: guest is choosing */
    GP_PLAYING,
    GP_OVER,        /* see reason */
} gp_state_t;

typedef enum {
    GPE_INVITE = 1, GPE_SEATED, GPE_STARTED, GPE_PEER_MOVE, GPE_CLOSED, GPE_RESTORED, GPE_STALLED,
} gp_event_t;

typedef struct {
    uint32_t node, t;
    uint16_t session;
    uint8_t game;
    bool used, to_all;
} gp_invite_t;

typedef struct {
    comm_t *c;
    const gp_rules_t *const *rules; /* NULL-terminated */
    void (*on_event)(void *ctx, gp_event_t e);
    void *ev_ctx;
    gp_state_t st;
    const gp_rules_t *r;
    uint32_t peer;
    uint16_t session;
    bool host, to_all;
    uint8_t my_colour;
    uint16_t ply;                 /* moves made in this session */
    uint8_t reason;
    bool by_peer;                 /* the other side closed the session */
    gp_invite_t inv[GP_INVITES];
    /* message in flight */
    uint32_t tx;
    uint8_t tx_type;
    /* our last move, kept until it is confirmed */
    bool move_open, stalled;
    uint8_t move[GP_DATA_MAX], move_len, retries, resyncs;
    bool want_state, send_state;
    uint16_t state_ply;           /* move number of the position sent last */
    uint32_t t, rng;
    /* the session closed last: must not come back */
    uint32_t dead_peer;
    uint16_t dead_session;
    uint32_t gen;
} gpair_t;

void gp_init(gpair_t *g, comm_t *c, const gp_rules_t *const *rules, uint32_t seed);
mbp_ack_t gp_on_game(gpair_t *g, uint32_t node, const mbp_msg_t *m);
void gp_on_tx(gpair_t *g, uint32_t handle, uint8_t type, comm_tx_t res, uint8_t ack);
void gp_tick(gpair_t *g, uint32_t now);

bool gp_invite(gpair_t *g, uint32_t node, uint8_t game, uint32_t now);
bool gp_accept(gpair_t *g, int invite, uint32_t now);
void gp_decline(gpair_t *g, int invite, uint32_t now);
bool gp_start(gpair_t *g, uint8_t my_colour, uint32_t now);
bool gp_move(gpair_t *g, const uint8_t *data, size_t len, uint32_t now);
bool gp_sync(gpair_t *g);                          /* ask for the other side's board */
void gp_leave(gpair_t *g, uint8_t reason, uint32_t now); /* close, whatever the state */
int gp_invites(const gpair_t *g);
static inline bool gp_busy(const gpair_t *g) { return g->st != GP_IDLE && g->st != GP_OVER; }
const char *gp_state_name(gp_state_t s);
#endif
