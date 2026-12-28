#ifndef FAKERADIO_H
#define FAKERADIO_H
/*
 * SIMULATED ThinkNode M2 pair for host tests: the serial API of Meshtastic
 * 2.6.5 (as read in its source) and a lossy radio channel. It is written from
 * the same source as the client, so it cannot prove wire compatibility; the
 * official protobufs are checked in tests/bridge.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FR_AIR 64
#define FR_RADIOS 3

struct fradio;
typedef struct {
    bool used;
    uint32_t at, id, from, to, port, req;
    uint8_t dst, err;
    bool routing, want_resp, want_ack;
    uint8_t data[240];
    size_t len;
} fr_flight_t;

typedef struct {
    struct fradio *r[FR_RADIOS];
    int n;
    fr_flight_t f[FR_AIR];
    int loss_pct, dup_pct;       /* app-visible loss after the radios' own retries, and repeats */
    bool pki_unknown;            /* addressed packets fail with PKI_UNKNOWN_PUBKEY */
    bool duty_limit;
    int drop_confirm;            /* lose the next n MBP_ACK messages */
    bool close_loss;             /* as measured on the bench: a packet right behind the radio's
                                    own receipt is not received */
    uint32_t rng, sent, lost;
    uint32_t unix_time;          /* 0 = the radios do not know the time */
} fr_air_t;

typedef struct fradio {
    uint32_t node;
    char lname[40], sname[6];
    uint8_t lora[128], dev[128], chan[128];
    size_t nlora, ndev, nchan;
    bool managed;
    void (*deliver)(void *ctx, const uint8_t *d, size_t n);
    void *ctx;
    fr_air_t *air;
    int idx;
    uint8_t uart[256];           /* the real receive buffer size */
    size_t nuart;
    uint32_t overflow, t_poll, t_last_rx;
    uint8_t rx[520];
    size_t rxn;
    bool powered, serial_on, session, in_edit;
    uint32_t reboot_at, boot_at;
    uint32_t commits, reboots, admin_rx, bad_rx;
    uint32_t t_receipt;          /* the receipt for a received packet is on the air until then */
    uint32_t now;
} fradio_t;

void fr_air_init(fr_air_t *a, uint32_t seed);
void fr_init(fradio_t *r, fr_air_t *a, uint32_t node, const char *lname,
             void (*deliver)(void *ctx, const uint8_t *d, size_t n), void *ctx);
void fr_write(fradio_t *r, const uint8_t *d, size_t n); /* bytes from the CrowPanel */
void fr_tick(fr_air_t *a, uint32_t now);
void fr_power(fradio_t *r, bool on);
/* A packet appears at radio r as if received from the air. */
void fr_inject(fradio_t *r, uint32_t from, uint32_t to, uint32_t port, const uint8_t *d, size_t n);
#endif
