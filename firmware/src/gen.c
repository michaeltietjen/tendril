#include "gen.h"
#include "music.h"

/* Step length in MIDI clock ticks (24 per quarter), slowest to fastest. */
static const uint8_t MELODY_TICKS[GEN_RATES] = { 24, 12, 6 };     /* 1/4 1/8 1/16 */
static const uint8_t CHORD_TICKS[GEN_RATES]  = { 192, 96, 48 };   /* 2 bars, 1 bar, 1/2 */

static uint32_t rnd(gen_t *g)
{
    /* xorshift32 */
    uint32_t x = g->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

static uint32_t rnd_below(gen_t *g, uint32_t n)
{
    return n ? (rnd(g) % n) : 0;
}

void gen_init(gen_t *g, uint32_t seed)
{
    g->density     = 90;
    g->range       = 40;
    g->randomness  = 50;
    g->repeat      = 0;
    g->loop_len    = 8;
    g->freeze      = false;
    g->chord_mode  = false;
    g->rate_idx    = 1;
    g->running     = false;
    g->step        = 0;
    g->last_deg    = 0;
    g->rng         = seed ? seed : 0x5EED1234u;
    g->bpm         = GEN_BPM_DEFAULT;
    g->next_ms     = 0;
    g->ext_last_ms = 0;
    g->ext_seen    = false;
    g->ext_ticks   = 0;
    g->beat_ticks  = 0;
    g->beat_t0     = 0;
    g->chord_n     = 0;
    g->centre      = 0;
    g->filled      = 0;
    g->tap_prev_ms = 0;
    g->tap_n       = 0;
    g->beat_flash_until = 0;
    for (int i = 0; i < GEN_MAX_LOOP; i++) {
        g->buf[i].deg  = 0;
        g->buf[i].fire = 0;
        g->buf[i].vel  = 0;
    }
}

uint8_t gen_step_ticks(const gen_t *g)
{
    uint8_t r = g->rate_idx < GEN_RATES ? g->rate_idx : 1;
    return g->chord_mode ? CHORD_TICKS[r] : MELODY_TICKS[r];
}

uint32_t gen_step_ms(const gen_t *g)
{
    /* ms per tick = 60000 / (bpm * 24) = 2500 / bpm */
    return (uint32_t)gen_step_ticks(g) * 2500u / (g->bpm ? g->bpm : GEN_BPM_DEFAULT);
}

bool gen_ext_active(const gen_t *g, uint32_t now_ms)
{
    return g->ext_seen && (uint32_t)(now_ms - g->ext_last_ms) < GEN_EXT_TIMEOUT_MS;
}

void gen_track_clock(gen_t *g, uint32_t now_ms)
{
    if (!gen_ext_active(g, now_ms)) {
        g->beat_ticks = 0;          /* clock (re)appeared: start a fresh count */
        g->beat_t0    = now_ms;
    }
    g->ext_seen    = true;
    g->ext_last_ms = now_ms;
    if (++g->beat_ticks >= 24) {
        uint32_t beat = now_ms - g->beat_t0;   /* ms per quarter note */
        if (beat > 0) {
            uint32_t bpm = (60000u + beat / 2u) / beat;
            if (bpm >= GEN_BPM_MIN && bpm <= GEN_BPM_MAX) {
                g->bpm = (uint16_t)bpm;
            }
        }
        g->beat_ticks = 0;
        g->beat_t0    = now_ms;
    }
}

void gen_start(gen_t *g, uint32_t now_ms)
{
    g->running   = true;
    g->step      = 0;
    g->ext_ticks = 0;
    g->next_ms   = now_ms;      /* first step on the next pass */
    g->rng      ^= now_ms * 2654435761u;   /* human timing adds entropy */
    if (g->rng == 0) {
        g->rng = 0x5EED1234u;
    }
}

static void release_chord(gen_t *g, voices_t *vs)
{
    for (int i = 0; i < g->chord_n; i++) {
        voices_off(vs, g->chord[i]);
    }
    g->chord_n = 0;
}

void gen_stop(gen_t *g, voices_t *vs)
{
    g->running = false;
    release_chord(g, vs);
    voices_off_owner(vs, OWN_GEN);
    voices_cc(vs, 123, 0);
}

void gen_set_loop_len(gen_t *g, uint8_t len)
{
    if (len != 4 && len != 8 && len != 16) {
        len = 8;
    }
    g->loop_len = len;
    if (g->step >= len) {
        g->step = 0;
    }
}

void gen_set_rate(gen_t *g, int dir)
{
    int r = g->rate_idx + (dir > 0 ? 1 : -1);
    if (r < 0) {
        r = 0;
    }
    if (r >= GEN_RATES) {
        r = GEN_RATES - 1;
    }
    g->rate_idx = (uint8_t)r;
}

void gen_set_chord_mode(gen_t *g, voices_t *vs, bool on)
{
    if (on == g->chord_mode) {
        return;
    }
    release_chord(g, vs);
    voices_off_owner(vs, OWN_GEN);
    g->chord_mode = on;
    g->last_deg   = 0;
    g->filled     = 0;
    /* the loop holds degrees of a different kind now: start it afresh */
    for (int i = 0; i < GEN_MAX_LOOP; i++) {
        g->buf[i].fire = 0;
        g->buf[i].deg  = 0;
    }
}

void gen_tap(gen_t *g, uint32_t now_ms)
{
    uint32_t ivl = now_ms - g->tap_prev_ms;
    bool fresh = g->tap_prev_ms == 0 || ivl > 2000u || ivl < 200u;

    g->tap_prev_ms = now_ms ? now_ms : 1;
    if (fresh) {
        g->tap_n = 0;
        return;
    }
    g->tap_ivl[g->tap_n % 3] = ivl;
    if (g->tap_n < 3) {
        g->tap_n++;
    }
    uint32_t sum = 0;
    for (int i = 0; i < g->tap_n; i++) {
        sum += g->tap_ivl[i];
    }
    uint32_t avg = sum / g->tap_n;
    uint32_t bpm = 60000u / (avg ? avg : 1);
    if (bpm < GEN_BPM_MIN) {
        bpm = GEN_BPM_MIN;
    }
    if (bpm > GEN_BPM_MAX) {
        bpm = GEN_BPM_MAX;
    }
    g->bpm = (uint16_t)bpm;
}

/* ---- degree choice ---------------------------------------------------- */

static int reflect(int d, int lo, int hi)
{
    if (hi <= lo) {
        return lo;
    }
    while (d < lo || d > hi) {
        if (d < lo) {
            d = 2 * lo - d;
        }
        if (d > hi) {
            d = 2 * hi - d;
        }
    }
    return d;
}

/* weight of an in-octave scale index: tonic, third and fifth favoured */
static uint32_t tone_weight(int idx, int len)
{
    if (idx == 0) {
        return 8;
    }
    if (len == 7) {
        return idx == 4 ? 6 : idx == 2 ? 5 : 2;
    }
    return idx == 2 ? 5 : 3;    /* pentatonic */
}

/* Mix of three pickers, crossfaded by RANDOMNESS:
 *   q = 0     all stepwise
 *   q = 64    all weighted
 *   q = 127   all uniform */
static int pick(gen_t *g, int lo, int hi, int len, int last, bool chordy)
{
    int q = g->randomness;
    int w_step = 127 - 2 * q;
    int w_uni  = 2 * q - 127;
    if (w_step < 0) {
        w_step = 0;
    }
    if (w_uni < 0) {
        w_uni = 0;
    }
    int r = (int)rnd_below(g, 127);

    if (r < w_step) {
        /* chords move by fourths/fifths and steps; melodies by small steps */
        static const int8_t MEL[] = { -2, -1, -1, 0, 1, 1, 2 };
        static const int8_t CHD[] = { 3, -3, 4, -4, 1, -1, 2 };
        int8_t dlt = chordy ? CHD[rnd_below(g, 7)] : MEL[rnd_below(g, 7)];
        if (chordy) {
            int d = (last + dlt) % len;
            return d < 0 ? d + len : d;
        }
        return reflect(last + dlt, lo, hi);
    }
    if (r < 127 - w_uni) {
        if (chordy) {
            /* I and V and IV/vi favoured */
            static const uint8_t CW[7] = { 8, 2, 2, 5, 6, 5, 1 };
            uint32_t pickw = rnd_below(g, 29);
            for (int i = 0; i < 7; i++) {
                if (pickw < CW[i]) {
                    return i;
                }
                pickw -= CW[i];
            }
            return 0;
        }
        uint32_t total = 0;
        for (int i = 0; i < len; i++) {
            total += tone_weight(i, len);
        }
        uint32_t pw = rnd_below(g, total);
        int idx = 0;
        for (int i = 0; i < len; i++) {
            uint32_t w = tone_weight(i, len);
            if (pw < w) {
                idx = i;
                break;
            }
            pw -= w;
        }
        /* any octave of that tone that lies in range */
        int cand[12];
        int nc = 0;
        for (int o = -5; o <= 5 && nc < 12; o++) {
            int d = idx + o * len;
            if (d >= lo && d <= hi) {
                cand[nc++] = d;
            }
        }
        if (nc == 0) {
            return reflect(idx, lo, hi);
        }
        return cand[rnd_below(g, (uint32_t)nc)];
    }
    if (chordy) {
        return (int)rnd_below(g, 7);
    }
    return lo + (int)rnd_below(g, (uint32_t)(hi - lo + 1));
}

/* ---- playing ---------------------------------------------------------- */

static void play_chord(gen_t *g, voices_t *vs, int degree, int root_pc,
                       int scale, int quality, uint8_t vel, uint32_t now_ms)
{
    uint8_t tones[MUSIC_MAX_CHORD];
    int tonic = 12 * GEN_CENTER_OCT + root_pc;     /* octave 3, folded below */
    int n = music_chord(tonic, scale, degree, quality, tones);
    uint8_t out[GEN_CHORD_MAX];
    int m = 0;

    /* simple voice leading: fold every tone into the octave around the
     * previous chord's centre (or C4 the first time) */
    int centre = g->centre ? g->centre : 60 + root_pc;
    int sum = 0;
    if (quality == QUAL_OPEN) {
        /* an open voicing keeps its shape: move it as a block, by octaves,
         * until its middle sits nearest the centre */
        int mid = 0;
        for (int i = 0; i < n; i++) {
            mid += tones[i];
        }
        mid /= (n ? n : 1);
        int shift = 0;
        while (mid + shift < centre - 6) {
            shift += 12;
        }
        while (mid + shift > centre + 6) {
            shift -= 12;
        }
        for (int i = 0; i < n; i++) {
            int t = tones[i] + shift;
            t = t < 0 ? 0 : t > 127 ? 127 : t;
            out[m++] = (uint8_t)t;
            sum += t;
        }
    } else {
        for (int i = 0; i < n; i++) {
            int t = tones[i];
            while (t < centre - 6) {
                t += 12;
            }
            while (t > centre + 6) {
                t -= 12;
            }
            out[m++] = (uint8_t)t;
            sum += t;
        }
    }
    /* follow the close voicing, but never wander far from middle C */
    centre = sum / (n ? n : 1);
    g->centre = (uint8_t)(centre < 54 ? 54 : centre > 70 ? 70 : centre);
    /* RANGE widens the voicing: a bass root, then a top root */
    int lowest = 127, highest = 0;
    for (int i = 0; i < m; i++) {
        lowest  = out[i] < lowest ? out[i] : lowest;
        highest = out[i] > highest ? out[i] : highest;
    }
    int root = tones[0];
    while (root >= lowest) {
        root -= 12;
    }
    if (g->range >= 43 && m < GEN_CHORD_MAX && root >= 24) {
        out[m++] = (uint8_t)root;
    }
    if (g->range >= 85 && m < GEN_CHORD_MAX) {
        int top = tones[0];
        while (top <= highest) {
            top += 12;
        }
        if (top <= 108) {
            out[m++] = (uint8_t)top;
        }
    }

    release_chord(g, vs);
    for (int i = 0; i < m; i++) {
        voices_on(vs, out[i], vel, OWN_GEN, now_ms, 0);
        g->chord[i] = out[i];
    }
    g->chord_n = (uint8_t)m;
}

void gen_do_step(gen_t *g, voices_t *vs, int root_pc, int scale, int quality,
                 uint32_t now_ms)
{
    if (g->step >= g->loop_len) {
        g->step = 0;
    }
    gen_step_t *st = &g->buf[g->step];
    int r = g->repeat;
    bool fresh;

    if (!(g->filled & (1u << g->step))) {
        fresh = true;           /* never generated yet: the first pass fills it */
    } else if (g->freeze || r >= 125) {
        fresh = false;
    } else {
        /* p(new) = ((127 - REPEAT) / 127)^2: 1 at the bottom, ~1/4 in the
         * middle (a slowly mutating loop), 0 at the top */
        uint32_t k = (uint32_t)(127 - r) * (uint32_t)(127 - r);
        fresh = rnd_below(g, 16129) < k;
    }

    if (fresh) {
        int len = g->chord_mode ? 7 : music_scale_len(scale);
        int lo, hi;
        if (g->chord_mode) {
            lo = 0;
            hi = 6;
        } else {
            /* half-span in scale degrees: ~half an octave .. two octaves */
            int half = len / 2 + (g->range * (2 * len - len / 2)) / 127;
            lo = -half;
            hi = half;
        }
        st->fire = rnd_below(g, 127) < g->density;
        st->deg  = (int8_t)pick(g, lo, hi, len, g->last_deg, g->chord_mode);
        st->vel  = (uint8_t)(78 + rnd_below(g, 40));
        g->filled |= (uint16_t)(1u << g->step);
    }

    if (st->fire) {
        if (g->chord_mode) {
            play_chord(g, vs, st->deg, root_pc, scale, quality, st->vel, now_ms);
        } else {
            int tonic = 12 * (GEN_CENTER_OCT + 1) + root_pc;
            int note = music_degree_note(tonic, scale, st->deg);
            uint32_t gate = gen_step_ms(g) * GEN_GATE_PCT / 100u;
            if (gate < 30u) {
                gate = 30u;
            }
            voices_on(vs, (uint8_t)note, st->vel, OWN_GEN, now_ms, gate);
        }
        g->last_deg = st->deg;
        g->beat_flash_until = now_ms + 60u;
    }
    g->step = (uint8_t)((g->step + 1) % g->loop_len);
}

void gen_tick(gen_t *g, voices_t *vs, int root_pc, int scale, int quality,
              uint32_t now_ms)
{
    if (!g->running) {
        return;
    }
    if (gen_ext_active(g, now_ms)) {
        return;     /* steps come from gen_ext_rt */
    }
    if ((int32_t)(now_ms - g->next_ms) >= 0) {
        gen_do_step(g, vs, root_pc, scale, quality, now_ms);
        uint32_t sm = gen_step_ms(g);
        g->next_ms += sm;
        if ((int32_t)(now_ms - g->next_ms) >= 0) {
            g->next_ms = now_ms + sm;   /* fell behind: resync, don't burst */
        }
    }
}

void gen_ext_rt(gen_t *g, voices_t *vs, uint8_t rt, int root_pc, int scale,
                int quality, uint32_t now_ms)
{
    switch (rt) {
    case 0xF8:
        gen_track_clock(g, now_ms);
        if (!g->running) {
            return;
        }
        if (++g->ext_ticks >= gen_step_ticks(g)) {
            g->ext_ticks = 0;
        }
        if (g->ext_ticks == 1 || gen_step_ticks(g) == 1) {
            gen_do_step(g, vs, root_pc, scale, quality, now_ms);
        }
        break;
    case 0xFA:      /* start: the next clock is the downbeat */
        g->running   = true;
        g->step      = 0;
        g->ext_ticks = 0;
        break;
    case 0xFB:      /* continue */
        g->running = true;
        break;
    case 0xFC:
        gen_stop(g, vs);
        break;
    default:
        break;
    }
}
