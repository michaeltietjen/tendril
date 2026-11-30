#include "midiq.h"

void midiq_init(midiq_t *q)
{
    q->head  = 0;
    q->count = 0;
}

uint8_t midi_msg_len(uint8_t status)
{
    if (status >= 0xF8u) {
        return 1;
    }
    switch (status & 0xF0u) {
    case 0xC0u:
    case 0xD0u:
        return 2;
    default:
        return 3;
    }
}

static midi_msg_t *at(midiq_t *q, uint8_t i)
{
    return &q->item[(uint8_t)((q->head + i) % MIDIQ_MAX)];
}

static void remove_at(midiq_t *q, uint8_t i)
{
    /* shift the tail down one, preserving order */
    for (uint8_t k = i; k + 1u < q->count; k++) {
        *at(q, k) = *at(q, (uint8_t)(k + 1u));
    }
    q->count--;
}

static bool is_note_off(const midi_msg_t *m)
{
    return (m->status & 0xF0u) == 0x80u ||
           ((m->status & 0xF0u) == 0x90u && m->d2 == 0);
}

bool midiq_push(midiq_t *q, midi_msg_t m)
{
    if (m.len == 0) {
        m.len = midi_msg_len(m.status);
    }

    if ((m.status & 0xF0u) == 0xB0u) {
        for (uint8_t i = 0; i < q->count; i++) {
            midi_msg_t *p = at(q, i);
            if (p->status == m.status && p->d1 == m.d1) {
                p->d2 = m.d2;
                return true;
            }
        }
    }

    if (q->count >= MIDIQ_MAX) {
        if (is_note_off(&m)) {
            uint8_t ch = m.status & 0x0Fu;
            for (uint8_t i = 0; i < q->count; i++) {
                midi_msg_t *p = at(q, i);
                if ((p->status & 0xF0u) == 0x90u && (p->status & 0x0Fu) == ch &&
                    p->d1 == m.d1 && p->d2 != 0) {
                    remove_at(q, i);    /* the note never sounded */
                    return true;
                }
            }
        }
        return false;
    }

    *at(q, q->count) = m;
    q->count++;
    return true;
}

bool midiq_pop(midiq_t *q, midi_msg_t *out)
{
    if (q->count == 0) {
        return false;
    }
    *out    = q->item[q->head];
    q->head = (uint8_t)((q->head + 1u) % MIDIQ_MAX);
    q->count--;
    return true;
}

uint8_t midiq_count(const midiq_t *q)
{
    return q->count;
}
