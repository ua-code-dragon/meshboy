#include "keymap.h"
#include <string.h>

const char *key_func_name(int f)
{
    static const char *const k[KF_COUNT] = {"LEFT", "UP", "DOWN", "RIGHT", "ENTER", "FIRE", "BOMB"};
    return f >= 0 && f < KF_COUNT ? k[f] : "?";
}

static const uint8_t k_default[KF_COUNT] = {1, 2, 3, 4, 5, KI_A, KI_B};

void keymap_default(keymap_t *m)
{
    memset(m, 0, sizeof(*m));
    memcpy(m->in, k_default, sizeof(k_default));
}

bool keymap_valid(const keymap_t *m)
{
    unsigned seen = 0;
    for (int f = 0; f < KF_COUNT; f++) {
        if (m->in[f] < 1 || m->in[f] > KI_LAST || (seen & (1u << m->in[f]))) return false;
        seen |= 1u << m->in[f];
    }
    return true;
}

bool keymap_is_default(const keymap_t *m)
{
    return memcmp(m->in, k_default, sizeof(k_default)) == 0;
}

int keymap_func_of(const keymap_t *m, int in)
{
    for (int f = 0; f < KF_COUNT; f++)
        if (m->in[f] == in) return f;
    return -1;
}

bool keymap_assign(keymap_t *m, int f, int in)
{
    if (f < 0 || f >= KF_COUNT || in < 1 || in > KI_LAST) return false;
    int other = keymap_func_of(m, in);
    if (other >= 0) m->in[other] = m->in[f];
    m->in[f] = (uint8_t)in;
    return true;
}

void keymap_seq_start(keymap_seq_t *s, const keymap_t *from)
{
    s->map = *from;
    s->step = 0;
    s->used = 0;
    s->active = true;
}

keymap_step_t keymap_seq_key(keymap_seq_t *s, int in)
{
    if (!s->active || in < 1 || in > KI_LAST) return KMS_BAD;
    if (s->used & (1u << in)) return KMS_TAKEN;
    keymap_assign(&s->map, s->step, in);
    s->used |= (uint8_t)(1u << in);
    if (++s->step < KF_COUNT - 1) return KMS_NEXT;
    s->active = false;
    return KMS_DONE;
}
