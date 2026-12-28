#ifndef SETTINGS_H
#define SETTINGS_H
/* Everything the user sets in configuration mode, except the touch, AD KEY and
 * game key records, which keep the format of the diagnostic firmware. */
#include <stdbool.h>
#include <stdint.h>
#include "mbproto.h"
#include "mtclient.h"

#define MBS_MAGIC 0x3153424Du /* 'MBS1' */
#define MBS_VERSION 1
#define MBS_BTN_UNUSED 0xFF

enum { MBS_KEY_KEEP = 0, /* leave the key that is in the radio */
       MBS_KEY_SET = 1 };

typedef struct {
    char nick[MBP_NICK_MAX + 1];
    char ch_name[12];
    uint8_t region, preset, role, hop_limit;
    uint8_t key_mode;
    uint8_t psk[32];
    uint8_t btn_pin;       /* not used since the pins are fixed (config.h); keeps the format */
    uint8_t sound;
    uint8_t ai_level, ai_colour;
    uint8_t nick_set;      /* chosen by the user, not the factory default */
    int16_t tz_min;
    uint8_t board_dark;    /* checkers and dots: 0 = light board, also in older records */
    uint8_t reserved[31];
} mb_settings_t;

void mbs_default(mb_settings_t *s, const char *unique_id);
bool mbs_valid(const mb_settings_t *s);
void mbs_key_from_passphrase(mb_settings_t *s, const char *phrase);
/* First four bytes of SHA-256(key) as 8 hex digits: lets people compare the
 * keys of two devices without showing them. */
void mbs_fingerprint(const uint8_t *key, uint8_t len, char out[9]);
/* Keys everybody knows: none, the Meshtastic defaults, SHA-256 of nothing. */
bool mbs_key_public(const uint8_t *key, uint8_t len);
/* The standard Meshboy key, the same in every device until the user sets a
 * phrase: SHA-256 of an empty phrase. It joins devices without any setting up;
 * it is no secret. */
void mbs_key_standard(mb_settings_t *s);
bool mbs_key_is_standard(const uint8_t *key, uint8_t len);
void mbs_want(const mb_settings_t *s, mtc_want_t *w);

/* name: the Meshtastic name, the same in every language; info: screen text */
typedef struct { uint8_t id; const char *name, *info; } mbs_choice_t;
extern const mbs_choice_t mbs_regions[], mbs_presets[];
extern const int mbs_nregions, mbs_npresets;
/* The name of an id, "other" or "UNSET" for the USB console; mbs_label() gives
 * those two in the language of the screen. */
const char *mbs_name(const mbs_choice_t *t, int n, uint32_t id);
const char *mbs_label(const mbs_choice_t *t, int n, uint32_t id);
#endif
