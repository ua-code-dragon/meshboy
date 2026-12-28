#include "gamekeys.h"
#include <string.h>

const char *gk_func_name(gk_func_t f)
{
    static const char *const k_names[GF_COUNT] = {"UP", "DOWN", "FIRE", "BOMB", "PAUSE"};
    return (unsigned)f < GF_COUNT ? k_names[f] : "?";
}

/* Default layout (project choice 2026-11-25): UP K2, DOWN K3, FIRE K4,
 * BOMB K1, PAUSE K5 (K<n> = AD KEY calibration state n). */
static const uint8_t k_default[GF_COUNT] = {2, 3, 4, 1, 5};

void gk_default(gk_map_t *m)
{
    memset(m, 0, sizeof(*m));
    memcpy(m->key, k_default, sizeof(k_default));
}

bool gk_valid(const gk_map_t *m)
{
    uint8_t seen = 0;
    for (int f = 0; f < GF_COUNT; f++) {
        uint8_t k = m->key[f];
        if (k < 1 || k > GK_KEYS || (seen & (1u << k))) {
            return false;
        }
        seen |= (uint8_t)(1u << k);
    }
    return true;
}

bool gk_is_default(const gk_map_t *m)
{
    return memcmp(m->key, k_default, sizeof(k_default)) == 0;
}

int gk_func_of(const gk_map_t *m, uint8_t key)
{
    for (int f = 0; f < GF_COUNT; f++) {
        if (m->key[f] == key) return f;
    }
    return -1;
}

bool gk_assign(gk_map_t *m, gk_func_t f, uint8_t key)
{
    if ((unsigned)f >= GF_COUNT || key < 1 || key > GK_KEYS) {
        return false;
    }
    int other = gk_func_of(m, key);
    if (other >= 0 && other != (int)f) {
        m->key[other] = m->key[f];
    }
    m->key[f] = key;
    return true;
}

void gk_seq_start(gk_seq_t *s, const gk_map_t *start)
{
    s->map = *start;
    s->step = 0;
    s->used = 0;
    s->active = true;
}

gk_seq_result_t gk_seq_key(gk_seq_t *s, uint8_t key)
{
    if (!s->active) {
        return GKS_IDLE;
    }
    if (key < 1 || key > GK_KEYS) {
        return GKS_BAD_KEY;
    }
    if (s->used & (1u << key)) {
        return GKS_TAKEN;
    }
    s->used |= (uint8_t)(1u << key);
    s->map.key[s->step++] = key;
    if (s->step >= GF_COUNT) {
        s->active = false; /* five different keys: one-to-one by construction */
        return GKS_DONE;
    }
    return GKS_NEXT;
}
