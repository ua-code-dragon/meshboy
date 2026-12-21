#ifndef MTCLIENT_H
#define MTCLIENT_H
/*
 * Meshtastic external client over a serial stream (ToRadio / FromRadio
 * protobufs, 0x94 0xC3 framing). Hardware-independent: bytes come in through
 * mtc_rx(), go out through a callback, time is passed in.
 *
 * Written against the firmware our radios run, 2.6.5.0d800b7 (commit
 * 0d800b7a22be675717f3d5cbff29e66234d88ffb), and checked against the official
 * Python protobufs in tests/bridge. Facts from that source which shape the code:
 *
 *  - SerialModule.cpp: the radio's UART receive buffer is 256 bytes and an idle
 *    port is polled every 250 ms (StreamAPI::readStream). So every frame we send
 *    is at most MTC_TX_MAX bytes, and the next one waits for the QueueStatus
 *    that answers the previous one.
 *  - AdminModule.cpp: admin messages from the serial client (from == 0) need no
 *    session key, unless security.is_managed is set. That is how the radio is
 *    configured over the UART.
 *  - set_config replaces a whole section, so sections are edited as raw
 *    protobuf: unknown fields are kept.
 *  - A heartbeat gets no reply in this version. The link is checked with a
 *    device metadata request to our own node, which never reaches the air.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MTC_BROADCAST 0xFFFFFFFFu
#define MTC_FRAME_MAX 512     /* MAX_TO_FROM_RADIO_SIZE */
#define MTC_TX_MAX 244        /* header included; must stay under 256 */
#define MTC_PAYLOAD_MAX 200   /* Data.payload we are ready to send */

enum { MT_PORT_TEXT = 1, MT_PORT_ROUTING = 5, MT_PORT_ADMIN = 6, MT_PORT_PRIVATE = 256 };

/* Routing.Error values used here */
enum {
    MT_ERR_NONE = 0, MT_ERR_NO_ROUTE = 1, MT_ERR_GOT_NAK = 2, MT_ERR_TIMEOUT = 3,
    MT_ERR_NO_INTERFACE = 4, MT_ERR_MAX_RETRANSMIT = 5, MT_ERR_NO_CHANNEL = 6,
    MT_ERR_TOO_LARGE = 7, MT_ERR_NO_RESPONSE = 8, MT_ERR_DUTY_CYCLE = 9,
    MT_ERR_PKI_FAILED = 34, MT_ERR_PKI_UNKNOWN_PUBKEY = 35,
    MT_ERR_PKI_SEND_FAIL = 39,
};
/* English, for the USB console; the chat page has its own screen texts */
const char *mt_err_name(uint32_t e);

typedef enum {
    MTC_OFF = 0,
    MTC_WAKE,     /* waking the radio's UART reader */
    MTC_SYNC,     /* waiting for the configuration dump */
    MTC_READY,
    MTC_APPLY,    /* writing settings */
    MTC_REBOOT,   /* settings committed, radio restarting */
} mtc_state_t;

typedef struct {
    uint32_t from, to, id, rx_time;
    uint32_t portnum, request_id;
    const uint8_t *payload;
    size_t len;
    float snr;
    int32_t rssi;
    uint8_t hop_limit, hop_start, channel;
    bool pki;
} mtc_packet_t;

typedef struct {
    uint32_t num, last_heard;
    char long_name[40];
    char short_name[6];
    float snr;
    uint8_t hops;
    bool has_user, has_key;
} mtc_node_t;

/* What the radio reported, refreshed by every sync */
typedef struct {
    uint32_t node;
    char fw[20];
    char long_name[40], short_name[6];
    uint32_t region, preset, hop_limit, channel_num, role;
    bool use_preset, tx_enabled, managed, power_saving;
    bool override_freq;
    char ch_name[12];
    uint8_t psk[32];
    uint8_t psk_len;
    bool serial_enabled, serial_override;
    uint32_t serial_rxd, serial_txd, serial_baud, serial_mode;
    bool have_lora, have_device, have_channel, have_owner;
} mtc_radio_t;

/* Wanted configuration. A NULL/false member means "leave as it is". */
typedef struct {
    uint32_t region, preset, role;
    uint8_t hop_limit;
    char ch_name[12];
    bool set_psk;
    uint8_t psk[32];
    char long_name[40], short_name[5]; /* empty = leave */
} mtc_want_t;

enum { MTC_D_OWNER = 1, MTC_D_LORA = 2, MTC_D_DEVICE = 4, MTC_D_CHANNEL = 8 };
typedef enum {
    MTC_AP_NONE = 0, MTC_AP_RUNNING, MTC_AP_OK, MTC_AP_ALREADY, /* nothing to change */
    MTC_AP_VERIFY_FAILED, MTC_AP_NO_ANSWER, MTC_AP_MANAGED, MTC_AP_NOT_READY,
} mtc_apply_t;
const char *mtc_apply_name(mtc_apply_t a); /* USB console */
const char *mtc_apply_text(mtc_apply_t a); /* screen */

struct mtc;
typedef struct {
    void (*write)(void *ctx, const uint8_t *data, size_t len);
    void (*on_packet)(void *ctx, const mtc_packet_t *p);
    void (*on_routing)(void *ctx, uint32_t request_id, uint32_t from, uint32_t error);
    void (*on_node)(void *ctx, const mtc_node_t *n);
    void (*on_state)(void *ctx, mtc_state_t st);
} mtc_io_t;

typedef struct mtc {
    mtc_io_t io;
    void *ctx;
    mtc_state_t st;
    uint32_t t_state, t_last_rx, t_last_tx, t_ping, t_busy;
    bool pinged, synced_once;
    uint32_t busy_id;         /* packet waiting for its QueueStatus, 0 = none */
    uint32_t nonce, rng;
    /* frame parser */
    uint8_t rx[MTC_FRAME_MAX + 4];
    uint16_t rxn;
    /* raw configuration sections for read-modify-write */
    uint8_t raw_lora[128], raw_dev[128], raw_chan[128];
    uint16_t n_lora, n_dev, n_chan;
    bool raw_bad;             /* a section did not fit: refuse to write it back */
    mtc_radio_t r;
    /* settings writer */
    mtc_want_t want;
    uint8_t steps, step_wait, step_tries;
    uint32_t step_id;
    bool verify;
    mtc_apply_t apply;
    uint8_t apply_diff;
    /* counters for the link page */
    uint32_t rx_bytes, tx_bytes, rx_frames, tx_frames, rx_bad, rx_skipped, syncs, lost;
    uint8_t q_free, q_max;
} mtc_t;

void mtc_init(mtc_t *m, const mtc_io_t *io, void *ctx, uint32_t seed);
void mtc_start(mtc_t *m, uint32_t now);  /* (re)connect from scratch */
void mtc_stop(mtc_t *m);
/* The serial line appeared or went quiet. A restart after writing settings is
 * expected and does not end the session. */
void mtc_link(mtc_t *m, bool up, uint32_t now);
void mtc_rx(mtc_t *m, const uint8_t *data, size_t len, uint32_t now);
void mtc_tick(mtc_t *m, uint32_t now);
static inline bool mtc_ready(const mtc_t *m) { return m->st == MTC_READY; }
bool mtc_can_send(const mtc_t *m);
/* Returns the mesh packet id, 0 if the packet could not be sent now. */
uint32_t mtc_send(mtc_t *m, uint32_t now, uint32_t to, uint32_t portnum, const uint8_t *payload,
                  size_t len, bool want_ack, bool want_response);
bool mtc_set_time(mtc_t *m, uint32_t now, uint32_t unix_time);
/* Difference between the radio's settings and the wanted ones (MTC_D_*). */
uint8_t mtc_diff(const mtc_t *m, const mtc_want_t *w);
/* Write the differing sections, let the radio restart, read back, compare. */
mtc_apply_t mtc_apply_settings(mtc_t *m, uint32_t now, const mtc_want_t *w);
const char *mtc_state_name(mtc_state_t s); /* USB console */
const char *mtc_state_text(mtc_state_t s); /* screen */
#endif
