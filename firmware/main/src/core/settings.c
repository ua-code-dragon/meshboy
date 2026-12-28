#include "settings.h"
#include <stdio.h>
#include <string.h>
#include "sha256.h"
#include "core/utf8.h"
#include "lang/mb_lang.h"

/* Config.LoRaConfig.RegionCode; duty cycle and power from RadioInterface.cpp */
const mbs_choice_t mbs_regions[] = {
    {3, "EU_868", TXT_RADIO_EU_868},
    {15, "UA_868", TXT_RADIO_UA_868},
    {2, "EU_433", TXT_RADIO_EU_433},
    {14, "UA_433", TXT_RADIO_UA_433},
    {1, "US", TXT_RADIO_US},
};
const int mbs_nregions = sizeof(mbs_regions) / sizeof(mbs_regions[0]);

/* Config.LoRaConfig.ModemPreset */
const mbs_choice_t mbs_presets[] = {
    {0, "LONG_FAST", TXT_RADIO_LONG_FAST},
    {7, "LONG_MODERATE", TXT_RADIO_LONG_MODERATE},
    {4, "MEDIUM_FAST", TXT_RADIO_MEDIUM_FAST},
    {6, "SHORT_FAST", TXT_RADIO_SHORT_FAST},
};
const int mbs_npresets = sizeof(mbs_presets) / sizeof(mbs_presets[0]);

const char *mbs_name(const mbs_choice_t *t, int n, uint32_t id)
{
    for (int i = 0; i < n; i++)
        if (t[i].id == id) return t[i].name;
    return id ? "other" : "UNSET";
}

const char *mbs_label(const mbs_choice_t *t, int n, uint32_t id)
{
    for (int i = 0; i < n; i++)
        if (t[i].id == id) return t[i].name;
    return id ? TXT_RADIO_OTHER : TXT_RADIO_UNSET;
}

void mbs_default(mb_settings_t *s, const char *unique_id)
{
    memset(s, 0, sizeof(*s));
    size_t n = strlen(unique_id);
    snprintf(s->nick, sizeof(s->nick), "MB-%s", n >= 4 ? unique_id + n - 4 : unique_id);
    snprintf(s->ch_name, sizeof(s->ch_name), "Meshboy");
    s->region = 3;     /* EU_868 */
    s->preset = 0;     /* LONG_FAST */
    s->role = 0;       /* CLIENT */
    s->hop_limit = 3;
    mbs_key_standard(s);
    s->btn_pin = MBS_BTN_UNUSED;
    s->sound = 1;
    s->ai_level = 1;
    s->tz_min = 120;
}

bool mbs_valid(const mb_settings_t *s)
{
    if (memchr(s->nick, 0, sizeof(s->nick)) == NULL || !mbp_nick_ok(s->nick)) return false;
    if (memchr(s->ch_name, 0, sizeof(s->ch_name)) == NULL || !s->ch_name[0]) return false;
    return s->region > 0 && s->hop_limit >= 1 && s->hop_limit <= 7 && s->key_mode <= 1 &&
           s->tz_min >= -720 && s->tz_min <= 840;
}

void mbs_key_from_passphrase(mb_settings_t *s, const char *phrase)
{
    sha256(phrase, strlen(phrase), s->psk);
    s->key_mode = MBS_KEY_SET;
}

void mbs_fingerprint(const uint8_t *key, uint8_t len, char out[9])
{
    uint8_t h[32];
    sha256(key, len, h);
    snprintf(out, 9, "%02X%02X%02X%02X", h[0], h[1], h[2], h[3]);
}

void mbs_key_standard(mb_settings_t *s)
{
    mbs_key_from_passphrase(s, "");
}

bool mbs_key_is_standard(const uint8_t *key, uint8_t len)
{
    uint8_t h[32];
    sha256("", 0, h);
    return len == 32 && memcmp(key, h, 32) == 0;
}

bool mbs_key_public(const uint8_t *key, uint8_t len)
{
    /* no key, one of the ten keys published by Meshtastic, or ours */
    return len <= 1 || mbs_key_is_standard(key, len);
}

void mbs_want(const mb_settings_t *s, mtc_want_t *w)
{
    memset(w, 0, sizeof(*w));
    w->region = s->region;
    w->preset = s->preset;
    w->role = s->role;
    w->hop_limit = s->hop_limit;
    snprintf(w->ch_name, sizeof(w->ch_name), "%s", s->ch_name);
    w->set_psk = s->key_mode == MBS_KEY_SET;
    if (w->set_psk) memcpy(w->psk, s->psk, 32);
    snprintf(w->long_name, sizeof(w->long_name), "%s", s->nick);
    /* short name: as many whole characters as fit into 4 bytes */
    size_t n = 0, len = strlen(s->nick);
    while (n < len) {
        uint32_t cp;
        int k = utf8_decode(s->nick + n, len - n, &cp);
        if (k < 0 || n + (size_t)k > 4) break;
        n += (size_t)k;
    }
    memcpy(w->short_name, s->nick, n);
}
