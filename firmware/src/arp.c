#include "arp.h"

/* step length in MIDI clock ticks (24 per quarter) */
static const uint8_t ARP_TICKS[ARP_RATES] = { 24, 12, 8, 6, 4, 3 };

void arp_init(arp_t *a, uint32_t seed)
{
    a->pattern = ARP_OFF;
    a->rate    = 3;          /* 1/16 */
    a->running = false;
    a->idx     = 0;
    a->dir     = 1;
    a->next_ms = 0;
    a->rng     = seed ? seed : 0xA5A5F00Du;
}

void arp_next_pattern(arp_t *a)
{
    a->pattern = (uint8_t)((a->pattern + 1) % ARP_PATTERNS);
}

void arp_set_rate_pos(arp_t *a, uint8_t pos)
{
    int r = (pos * ARP_RATES) / 128;
    a->rate = (uint8_t)(r >= ARP_RATES ? ARP_RATES - 1 : r);
}

uint32_t arp_step_ms(const arp_t *a, uint16_t bpm)
{
    uint8_t r = a->rate < ARP_RATES ? a->rate : 3;
    return (uint32_t)ARP_TICKS[r] * 2500u / (bpm ? bpm : 100u);
}

void arp_start(arp_t *a, uint32_t now_ms)
{
    a->running = true;
    a->idx     = -1;         /* "pick the first note" */
    a->dir     = 1;
    a->next_ms = now_ms;
}

void arp_stop(arp_t *a, voices_t *vs)
{
    a->running = false;
    voices_off_owner(vs, OWN_ARP);
}

static uint32_t rnd(arp_t *a)
{
    uint32_t x = a->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    a->rng = x;
    return x;
}

/* the next index, and whether it starts a cycle */
static int advance(arp_t *a, int n, bool *first)
{
    int i = a->idx;
    *first = false;

    switch (a->pattern) {
    case ARP_DOWN:
        i = (i < 0 || i <= 0) ? n - 1 : i - 1;
        *first = (i == n - 1);
        break;
    case ARP_UPDOWN:
        if (n == 1) {
            i = 0;
            *first = true;
            break;
        }
        if (i < 0) {
            i = 0;
            a->dir = 1;
        } else {
            if (i + a->dir < 0 || i + a->dir >= n) {
                a->dir = -a->dir;
            }
            i += a->dir;
        }
        *first = (i == 0);
        break;
    case ARP_RANDOM: {
        int j = (int)(rnd(a) % (uint32_t)n);
        if (n > 1 && j == i) {
            j = (j + 1) % n;        /* no immediate repeats */
        }
        i = j;
        *first = (i == 0);
        break;
    }
    case ARP_UP:
    default:
        i = (i < 0 || i >= n - 1) ? 0 : i + 1;
        *first = (i == 0);
        break;
    }
    return i;
}

void arp_tick(arp_t *a, voices_t *vs, const uint8_t *strings, int n,
              uint16_t bpm, uint32_t now_ms)
{
    if (!a->running || a->pattern == ARP_OFF || n < 1) {
        return;
    }
    if ((int32_t)(now_ms - a->next_ms) < 0) {
        return;
    }
    if (a->idx >= n) {
        a->idx = n - 1;     /* the chord shrank (spread or quality change) */
    }
    bool first;
    a->idx = advance(a, n, &first);

    uint32_t step = arp_step_ms(a, bpm);
    uint32_t gate = step * ARP_GATE_PCT / 100u;
    if (gate < 20u) {
        gate = 20u;
    }
    voices_on(vs, strings[a->idx], first ? ARP_ACCENT : ARP_VEL, OWN_ARP,
              now_ms, gate);

    a->next_ms += step;
    if ((int32_t)(now_ms - a->next_ms) >= 0) {
        a->next_ms = now_ms + step;     /* fell behind: resync, no burst */
    }
}
