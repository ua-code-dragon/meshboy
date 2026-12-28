#ifndef MBPROTO_H
#define MBPROTO_H
/*
 * Meshboy protocol, version 1: the content of Meshtastic PRIVATE_APP (256)
 * packets. Described for people in docs/PROTOCOL.md; keep both in step.
 *
 *   0  'M' 'B'        magic
 *   2  version        1
 *   3  type           mbp_type_t
 *   4  flags          MBF_*
 *   5  message id     u16, increments per message, random start at power-on
 *   7  timestamp      u32, Unix time (MBF_UNIX) or seconds since power-on
 *  11  sender         u8 length + UTF-8 nickname
 *   .  recipient      u8 length + UTF-8 nickname or "!8fcf2ea0" (node number),
 *                     length 0 = everyone
 *   .  body           depends on the type
 *
 * Numbers are little-endian.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MBP_VERSION 1
#define MBP_NICK_MAX 20   /* bytes: 20 Latin or 10 Ukrainian letters */
#define MBP_TEXT_MAX 140  /* bytes: 140 Latin or 70 Ukrainian letters */
#define MBP_HEAD_MAX (11 + 2 * (1 + MBP_NICK_MAX))
#define MBP_MAX 200       /* whole message; MTC_PAYLOAD_MAX */

typedef enum {
    MBP_TEXT = 0x01,          /* body: UTF-8 text */
    MBP_ACK = 0x02,           /* body: u16 message id, u8 mbp_ack_t */
    MBP_HELLO = 0x03,         /* body: u8 games bitmap, u8 1 = please answer */
    MBP_GAME_INVITE = 0x10,   /* body: u16 session, u8 game, u8 rules version */
    MBP_GAME_ACCEPT = 0x11,   /* body: u16 session */
    MBP_GAME_REJECT = 0x12,   /* body: u16 session, u8 mbp_reason_t */
    MBP_GAME_START = 0x13,    /* body: u16 session, u8 game, u8 colour of the accepter */
    MBP_GAME_MOVE = 0x14,     /* body: u16 session, u16 move number, game data */
    MBP_GAME_CLOSE = 0x15,    /* body: u16 session, u8 mbp_reason_t */
    MBP_GAME_STATE_REQ = 0x16,/* body: u16 session */
    MBP_GAME_STATE = 0x17,    /* body: u16 session, u8 game, game data */
} mbp_type_t;

enum { MBF_UNIX = 1, MBF_WANT_ACK = 2, MBF_REPEAT = 4 };

typedef enum {
    MBA_OK = 0,
    MBA_REFUSED = 1,      /* understood, but not possible now (seat taken, busy) */
    MBA_UNSUPPORTED = 2,  /* unknown type, game or version */
    MBA_NO_SESSION = 3,   /* no such game session */
} mbp_ack_t;

typedef enum {
    MBR_NONE = 0, MBR_DECLINED, MBR_BUSY, MBR_TAKEN, MBR_UNSUPPORTED, MBR_CANCELLED,
    MBR_RESIGN, MBR_FINISHED, MBR_DRAW, MBR_TIMEOUT, MBR_DESYNC, MBR_NO_SESSION,
} mbp_reason_t;

enum { MBG_CHECKERS100 = 1, MBG_DOTS = 2 };  /* game ids; bit (id - 1) in the HELLO bitmap */

typedef struct {
    uint8_t type, flags;
    uint16_t id;
    uint32_t time;
    char from[MBP_NICK_MAX + 1];
    char to[MBP_NICK_MAX + 1]; /* "" = everyone */
    const uint8_t *body;
    size_t body_len;
} mbp_msg_t;

/* Returns the encoded length, 0 if it does not fit. */
size_t mbp_encode(const mbp_msg_t *m, uint8_t *out, size_t cap);
typedef enum { MBP_OK = 0, MBP_NOT_OURS, MBP_OTHER_VERSION, MBP_DAMAGED } mbp_dec_t;
mbp_dec_t mbp_decode(const uint8_t *in, size_t len, mbp_msg_t *m); /* body points into in */
bool mbp_needs_ack(uint8_t type);
const char *mbp_reason_name(uint8_t r);
/* Nickname rules: 1..MBP_NICK_MAX bytes of valid UTF-8, no control characters,
 * no spaces at either end. */
bool mbp_nick_ok(const char *s);

static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void wr32(uint8_t *p, uint32_t v)
{
    wr16(p, (uint16_t)v);
    wr16(p + 2, (uint16_t)(v >> 16));
}
#endif
