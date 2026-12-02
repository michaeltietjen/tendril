#include "fx.h"

/* intervals in MIDI clock ticks (24 per quarter note) */
static const uint8_t  ECHO_TICKS[ECHO_TIMES] = { 6, 8, 12, 18, 24 };
static const uint16_t LFO_TICKS[LFO_RATES]   = { 384, 192, 96, 48, 24, 12 };

static uint32_t ticks_ms(uint32_t ticks, uint16_t bpm)
{
    /* one tick = 60000 / (bpm * 24) ms = 2500 / bpm */
    return ticks * 2500u / (bpm ? bpm : 100u);
}

void fx_init(fx_t *fx)
{
    fx->echo_amount = 0;
    fx->echo_time   = 2;      /* 1/8 */
    fx->qn          = 0;
    fx->lfo_depth   = 0;
    fx->lfo_rate    = 2;      /* 1 bar */
    fx->centre      = 64;
    fx->last_sent   = -1;
    fx->last_ms     = 0;
    fx->t0          = 0;
}

/* ---- echo ------------------------------------------------------------ */

bool echo_on(const fx_t *fx)
{
    return fx->echo_amount >= ECHO_OFF_BELOW;
}

uint8_t echo_repeats(const fx_t *fx)
{
    if (!echo_on(fx)) {
        return 0;
    }
    return (uint8_t)(1 + (fx->echo_amount * 4) / 128);   /* 1..4 */
}

uint32_t echo_interval_ms(const fx_t *fx, uint16_t bpm)
{
    uint8_t t = fx->echo_time < ECHO_TIMES ? fx->echo_time : 2;
    return ticks_ms(ECHO_TICKS[t], bpm);
}

void echo_note(fx_t *fx, uint8_t note, uint8_t vel, uint8_t owner,
               uint16_t bpm, uint32_t now_ms)
{
    if (owner != OWN_STRUM && owner != OWN_GEN && owner != OWN_ARP) {
        return;     /* not glide, not auditions, not echoes of echoes */
    }
    int reps = echo_repeats(fx);
    uint32_t ivl = echo_interval_ms(fx, bpm);
    /* feedback 50% .. 80% per repeat, rising with the amount */
    uint32_t fb = 50u + (uint32_t)fx->echo_amount * 30u / 127u;
    uint32_t v = vel;

    for (int k = 1; k <= reps; k++) {
        v = v * fb / 100u;
        if (v < 8u || fx->qn >= ECHO_MAX_PENDING) {
            break;
        }
        echo_ev_t *e = &fx->q[fx->qn++];
        e->at   = now_ms + ivl * (uint32_t)k;
        e->note = note;
        e->vel  = (uint8_t)v;
    }
}

void echo_tick(fx_t *fx, voices_t *vs, uint16_t bpm, uint32_t now_ms)
{
    uint32_t gate = echo_interval_ms(fx, bpm) * 7u / 10u;
    if (gate > 300u) {
        gate = 300u;
    }
    if (gate < 30u) {
        gate = 30u;
    }
    uint8_t keep = 0;
    for (uint8_t i = 0; i < fx->qn; i++) {
        echo_ev_t e = fx->q[i];
        if ((int32_t)(now_ms - e.at) >= 0) {
            (void)voices_on_soft(vs, e.note, e.vel, OWN_ECHO, now_ms, gate);
        } else {
            fx->q[keep++] = e;
        }
    }
    fx->qn = keep;
}

void echo_clear(fx_t *fx)
{
    fx->qn = 0;
}

/* ---- lfo ------------------------------------------------------------- */

bool lfo_on(const fx_t *fx)
{
    return fx->lfo_depth >= LFO_OFF_BELOW;
}

uint32_t lfo_period_ms(const fx_t *fx, uint16_t bpm)
{
    uint8_t r = fx->lfo_rate < LFO_RATES ? fx->lfo_rate : 2;
    return ticks_ms(LFO_TICKS[r], bpm);
}

int lfo_value(const fx_t *fx, uint16_t bpm, uint32_t now_ms)
{
    uint32_t per = lfo_period_ms(fx, bpm);
    if (per == 0) {
        per = 1;
    }
    uint32_t ph = ((now_ms - fx->t0) % per) * 1000u / per;      /* 0..999 */
    /* triangle -1000..1000, starting at the centre and rising */
    int tri;
    if (ph < 250u) {
        tri = (int)ph * 4;
    } else if (ph < 750u) {
        tri = 2000 - (int)ph * 4;
    } else {
        tri = (int)ph * 4 - 4000;
    }
    int amp = fx->lfo_depth / 2;                                  /* +-63 */
    int v = fx->centre + (amp * tri) / 1000;
    return v < 0 ? 0 : v > 127 ? 127 : v;
}

void lfo_tick(fx_t *fx, voices_t *vs, uint16_t bpm, uint32_t now_ms)
{
    if (!lfo_on(fx)) {
        if (fx->last_sent >= 0) {
            voices_cc(vs, LFO_CC, fx->centre);     /* home again */
            fx->last_sent = -1;
        }
        return;
    }
    if (fx->last_sent < 0) {
        fx->t0 = now_ms;                           /* start from the centre */
    } else if ((uint32_t)(now_ms - fx->last_ms) < LFO_MIN_GAP_MS) {
        return;
    }
    int v = lfo_value(fx, bpm, now_ms);
    if (v != fx->last_sent) {
        voices_cc(vs, LFO_CC, (uint8_t)v);
        fx->last_sent = v;
        fx->last_ms   = now_ms;
    }
}

void lfo_set_centre(fx_t *fx, uint8_t centre)
{
    fx->centre = centre > 127 ? 127 : centre;
}
