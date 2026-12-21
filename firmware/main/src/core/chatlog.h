#ifndef CHATLOG_H
#define CHATLOG_H
/* Chat history: the last CHAT_MAX messages, in RAM. */
#include <stdbool.h>
#include <stdint.h>
#include "mbproto.h"

#define CHAT_MAX 80

typedef enum {
    CS_NONE = 0,   /* received message */
    CS_QUEUED,
    CS_SENT,       /* given to the radio */
    CS_HEARD,      /* on the air and confirmed by the recipient's radio or a relay */
    CS_READ,       /* confirmed by the recipient's Meshboy */
    CS_FAILED,
} chat_status_t;

typedef struct {
    uint32_t serial;  /* 1, 2, 3 ...; identifies the entry */
    uint32_t node;    /* sender, or recipient of an outgoing message; MTC_BROADCAST = all */
    uint32_t unix_s;  /* 0 = time unknown */
    uint32_t t_ms;
    uint8_t out, direct, plain, status, err;
    char nick[MBP_NICK_MAX + 6];
    char text[MBP_TEXT_MAX + 1];
} chat_msg_t;

typedef struct {
    chat_msg_t m[CHAT_MAX];
    uint32_t last;    /* serial of the newest entry, 0 = empty */
    uint32_t gen;     /* changes on every visible change */
} chatlog_t;

void chat_init(chatlog_t *c);
chat_msg_t *chat_add(chatlog_t *c);              /* cleared entry with a new serial */
chat_msg_t *chat_get(chatlog_t *c, uint32_t serial); /* NULL when it left the history */
uint32_t chat_first(const chatlog_t *c);         /* serial of the oldest kept entry */
void chat_set_status(chatlog_t *c, uint32_t serial, chat_status_t st, uint8_t err);
/* Copy text into an entry: cut at a character border, control characters and
 * invalid bytes replaced, so anything from the air is safe to draw. */
void chat_set_text(chat_msg_t *m, const char *s, size_t len);
/* Word wrap. Writes the byte offset of every line start, returns the line count.
 * width() gives the width of one character in columns. */
int text_wrap(const char *s, int cols, int (*width)(uint32_t cp), uint16_t *starts, int max);
#endif
