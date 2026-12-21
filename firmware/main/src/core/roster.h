#ifndef ROSTER_H
#define ROSTER_H
/*
 * People we can write to. An entry becomes a chat participant when a message
 * from that node arrives (msgs > 0). Nodes the radio knows but which have not
 * written yet are kept too, after the participants. When the table is full,
 * silent nodes make room first, then whoever was heard longest ago.
 */
#include <stdbool.h>
#include <stdint.h>
#include "mbproto.h"

#define ROSTER_MAX 24

typedef struct {
    uint32_t node;
    char nick[MBP_NICK_MAX + 1];
    uint32_t last_ms;   /* local time of the last message */
    uint32_t radio_heard; /* Unix time from the radio's node list, 0 = unknown */
    uint16_t msgs;      /* messages received from this node */
    int16_t snr_x4, rssi;
    uint8_t hops, games;
    bool meshboy;       /* speaks the Meshboy protocol */
    bool heard;         /* last_ms is valid */
} peer_t;

typedef struct {
    peer_t p[ROSTER_MAX];
    int n;
    uint32_t gen;       /* changes whenever the list changes */
} roster_t;

void roster_init(roster_t *r);
peer_t *roster_find(roster_t *r, uint32_t node);
peer_t *roster_touch(roster_t *r, uint32_t node, uint32_t now); /* a message arrived */
/* From the radio's node list: never pushes out a participant. */
void roster_known(roster_t *r, uint32_t node, const char *name, uint32_t radio_heard);
void roster_set_nick(roster_t *r, peer_t *p, const char *nick);
/* Order for display: participants, newest first, then silent nodes. */
int roster_sorted(const roster_t *r, uint8_t idx[ROSTER_MAX]);
/* Display name: the nickname, plus "#1a2b" when two nodes share it. */
void roster_label(const roster_t *r, uint32_t node, char *out, size_t cap);
#endif
