#ifndef COMM_H
#define COMM_H
/*
 * Communicator service: ties the Meshtastic client, the Meshboy protocol, the
 * chat history and the participant list together. It runs all the time, whatever
 * mode is on the screen. Hardware-independent; every call takes the time.
 *
 * Delivery of an addressed message:
 *   1. it is sent to the recipient's node with want_ack, so the two radios
 *      repeat it up to three times themselves;
 *   2. the recipient's Meshboy answers with MBP_ACK;
 *   3. no MBP_ACK in time (sooner if the other radio has confirmed the packet):
 *      the same message (same id) is sent again, up to
 *      COMM_TRIES times. The receiver recognises repeats, does not deliver them
 *      twice, and confirms again.
 * If the radio reports that the node's key is unknown, the message goes out on
 * the channel instead, with the recipient's node number ("!8fcf2ea0") as the
 * address.
 */
#include "chatlog.h"
#include "mbproto.h"
#include "mtclient.h"
#include "roster.h"

#define COMM_OUTQ 8
#define COMM_DEDUPE 32
#define COMM_TRIES 3
#define COMM_GAP_MS 1500u         /* shortest time between two packets to the air */
/* Silence after receiving: our radio is sending its own receipt then. Measured on
 * two ThinkNodes: a packet that follows a receipt within 0.4 s is often damaged at
 * the other end. The receipt takes 0.45 s with LONG_FAST. */
#define COMM_QUIET_MS 1200u
#define COMM_QUIET_SLOW_MS 2500u  /* slower presets */
#define COMM_ACK_WAIT_MS 35000u   /* LONG_FAST, three hops, radio retries included */
#define COMM_ACK_LATE_MS 15000u   /* after the other radio has confirmed: only MBP_ACK is missing */
#define COMM_RADIO_WAIT_MS 25000u /* broadcast: wait for a relay to be heard */
#define COMM_DUTY_WAIT_MS 60000u
#define COMM_DEDUPE_MS 900000u
#define COMM_HELLO_GAP_MS 20000u

typedef enum { COMM_TX_DELIVERED = 0, COMM_TX_REFUSED, COMM_TX_FAILED } comm_tx_t;

typedef struct {
    /* A game message for us. Returns what to write into the confirmation. */
    mbp_ack_t (*on_game)(void *ctx, uint32_t node, const mbp_msg_t *m);
    /* Fate of a game message sent with comm_send(). */
    void (*on_game_tx)(void *ctx, uint32_t handle, uint8_t type, comm_tx_t res, uint8_t ack);
    void (*on_chat)(void *ctx, const chat_msg_t *m); /* new incoming chat message */
    void *ctx;
} comm_hooks_t;

typedef enum { OQ_FREE = 0, OQ_QUEUED, OQ_WAIT } outq_state_t;

typedef struct {
    uint8_t st, type, tries, flags;
    bool want_ack, on_channel, radio_ok;
    bool reached;             /* the recipient's radio has confirmed it at least once */
    uint16_t id;
    uint32_t handle, node, packet, t, chat;
    uint8_t duty;
    char to[MBP_NICK_MAX + 1];
    uint8_t body_len;
    uint8_t body[MBP_TEXT_MAX];
} outq_t;

typedef struct {
    uint32_t node, t;
    uint16_t id;
    uint8_t type, ack;
    bool used;
} seen_t;

enum { CLK_NONE = 0, CLK_PEER, CLK_RADIO, CLK_MANUAL };

typedef struct {
    mtc_t mt;
    chatlog_t chat;
    roster_t peers;
    comm_hooks_t hooks;
    char nick[MBP_NICK_MAX + 1];
    uint8_t games;            /* our HELLO bitmap */
    outq_t q[COMM_OUTQ];
    seen_t seen[COMM_DEDUPE];
    uint16_t next_id;
    uint32_t next_handle, t_air, rng;
    bool air_used;
    uint32_t t_heard;
    bool heard;               /* t_heard is valid: keep silent for COMM_QUIET_MS */
    uint32_t t_hello;
    bool hello_used;
    uint32_t hello_reply_at;
    bool hello_reply;
    /* clock */
    uint32_t clk_unix, clk_ms;
    uint8_t clk_src;
    uint32_t unread;
    /* counters */
    uint32_t rx_msgs, rx_repeats, rx_foreign, rx_damaged, tx_msgs, tx_repeats, tx_failed;
    uint32_t now;
} comm_t;

/* write() receives the comm_t as its context. */
void comm_init(comm_t *c, void (*write)(void *ctx, const uint8_t *data, size_t len),
               const comm_hooks_t *h, uint32_t seed);
void comm_set_nick(comm_t *c, const char *nick);
void comm_rx(comm_t *c, const uint8_t *data, size_t len, uint32_t now);
void comm_tick(comm_t *c, uint32_t now);

/* Chat. node = MTC_BROADCAST for everyone. Returns the chat serial, 0 = queue full. */
uint32_t comm_chat(comm_t *c, uint32_t node, const char *text, uint32_t now);
/* Other message types. Returns a handle for on_game_tx, 0 = queue full. */
uint32_t comm_send(comm_t *c, uint32_t node, uint8_t type, const uint8_t *body, size_t len,
                   uint32_t now);
void comm_cancel(comm_t *c, uint32_t handle);
bool comm_hello(comm_t *c, bool ask, uint32_t now); /* false = asked too soon */

void comm_set_clock(comm_t *c, uint32_t unix_s, uint8_t src, uint32_t now);
uint32_t comm_unix(const comm_t *c, uint32_t now); /* 0 = unknown */
int comm_queued(const comm_t *c);
#endif
