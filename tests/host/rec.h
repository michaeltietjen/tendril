/* Test helper: a MIDI sink that records every message. */
#ifndef SP1_TEST_REC_H
#define SP1_TEST_REC_H
#include <stdint.h>
#include <string.h>

#define REC_MAX 4096

typedef struct { uint8_t s, d1, d2; } rec_msg_t;
typedef struct { rec_msg_t m[REC_MAX]; int n; } rec_t;

static inline void rec_out(uint8_t s, uint8_t d1, uint8_t d2, void *ctx)
{
    rec_t *r = (rec_t *)ctx;
    if (r->n < REC_MAX) {
        r->m[r->n].s = s; r->m[r->n].d1 = d1; r->m[r->n].d2 = d2;
        r->n++;
    }
}

static inline void rec_clear(rec_t *r) { r->n = 0; }

static inline int rec_count(const rec_t *r, uint8_t status_hi)
{
    int c = 0;
    for (int i = 0; i < r->n; i++) {
        c += ((r->m[i].s & 0xF0) == status_hi) ? 1 : 0;
    }
    return c;
}

static inline int rec_has_cc(const rec_t *r, uint8_t cc, int value)
{
    for (int i = 0; i < r->n; i++) {
        if ((r->m[i].s & 0xF0) == 0xB0 && r->m[i].d1 == cc &&
            (value < 0 || r->m[i].d2 == value)) {
            return 1;
        }
    }
    return 0;
}

/* Replays the log and returns how many notes are left sounding. */
static inline int rec_hanging(const rec_t *r)
{
    int on[128];
    memset(on, 0, sizeof(on));
    for (int i = 0; i < r->n; i++) {
        uint8_t hi = r->m[i].s & 0xF0;
        if (hi == 0x90 && r->m[i].d2 > 0) on[r->m[i].d1] = 1;
        if (hi == 0x80 || (hi == 0x90 && r->m[i].d2 == 0)) on[r->m[i].d1] = 0;
        if (hi == 0xB0 && r->m[i].d1 == 123) memset(on, 0, sizeof(on));
    }
    int c = 0;
    for (int i = 0; i < 128; i++) c += on[i];
    return c;
}

/* Max simultaneous notes over the log. */
static inline int rec_max_poly(const rec_t *r)
{
    int on[128], cur = 0, mx = 0;
    memset(on, 0, sizeof(on));
    for (int i = 0; i < r->n; i++) {
        uint8_t hi = r->m[i].s & 0xF0, n = r->m[i].d1;
        if (hi == 0x90 && r->m[i].d2 > 0 && !on[n]) { on[n] = 1; cur++; }
        if ((hi == 0x80 || (hi == 0x90 && r->m[i].d2 == 0)) && on[n]) { on[n] = 0; cur--; }
        if (cur > mx) mx = cur;
    }
    return mx;
}

#endif
