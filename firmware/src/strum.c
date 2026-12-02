#include "strum.h"
#include "music.h"

void strum_init(strum_t *s)
{
    s->degree        = -1;
    s->latch         = false;
    s->held          = false;
    s->spread_oct    = 2;
    s->n             = 0;
    s->zone          = -1;
    s->pos           = 0;
    s->last_pluck_ms = 0;
}

/* The strings sit BETWEEN fader zones, like a harp: n strings make n + 1
 * zones, and crossing the boundary between zone k and k + 1 plucks string
 * k. A fader resting at the bottom is below every string, so a full
 * upstroke plays all of them, root first. */
static int zone_of(const strum_t *s, int cur, uint8_t pos)
{
    return music_zone(cur, pos, s->n + 1, STRUM_HYST_PCT);
}

void strum_seed(strum_t *s, uint8_t pos)
{
    s->pos  = pos;
    s->zone = (s->n > 0) ? zone_of(s, -1, pos) : -1;
}

void strum_rebuild(strum_t *s, int root_pc, int scale, int quality)
{
    s->n = 0;
    if (s->degree >= 0) {
        uint8_t tones[MUSIC_MAX_CHORD];
        int tonic = 12 * (STRUM_BASE_OCT + 1) + root_pc;
        int nt = music_chord(tonic, scale, s->degree, quality, tones);

        for (int o = 0; o < s->spread_oct; o++) {
            for (int i = 0; i < nt; i++) {
                int note = tones[i] + 12 * o;
                if (note <= 127 && s->n < STRUM_MAX_STRINGS - 1) {
                    s->strings[s->n++] = (uint8_t)note;
                }
            }
        }
        int top = tones[0] + 12 * s->spread_oct;
        if (top <= 127) {
            s->strings[s->n++] = (uint8_t)top;
        }
        /* An open voicing spans more than an octave, so stacked octaves
         * overlap: keep the harp strictly ascending, no doubled strings. */
        for (int i = 1; i < s->n; i++) {
            uint8_t v = s->strings[i];
            int j = i - 1;
            while (j >= 0 && s->strings[j] > v) {
                s->strings[j + 1] = s->strings[j];
                j--;
            }
            s->strings[j + 1] = v;
        }
        int w = 0;
        for (int i = 0; i < s->n; i++) {
            if (w == 0 || s->strings[i] != s->strings[w - 1]) {
                s->strings[w++] = s->strings[i];
            }
        }
        s->n = w;
    }
    strum_seed(s, s->pos);
}

void strum_set_spread(strum_t *s, uint8_t pos, int root_pc, int scale,
                      int quality)
{
    uint8_t oct = (uint8_t)(1 + (pos * 4) / 128);   /* 1..4 */
    if (oct != s->spread_oct) {
        s->spread_oct = oct;
        strum_rebuild(s, root_pc, scale, quality);
    }
}

void strum_silence(strum_t *s, voices_t *vs)
{
    (void)s;
    voices_off_owner(vs, OWN_STRUM);
}

void strum_chord_press(strum_t *s, voices_t *vs, int degree, int root_pc,
                       int scale, int quality)
{
    if (degree != s->degree) {
        voices_off_owner(vs, OWN_STRUM);
    }
    s->degree = degree;
    s->held   = true;
    strum_rebuild(s, root_pc, scale, quality);
}

void strum_chord_release(strum_t *s, voices_t *vs, int degree)
{
    if (degree != s->degree) {
        return;
    }
    s->held = false;
    if (!s->latch) {
        voices_off_owner(vs, OWN_STRUM);
        s->degree = -1;
        s->n      = 0;
    }
}

void strum_set_latch(strum_t *s, voices_t *vs, bool latch)
{
    s->latch = latch;
    if (!latch && !s->held) {
        voices_off_owner(vs, OWN_STRUM);
        s->degree = -1;
        s->n      = 0;
    }
}

static uint8_t speed_velocity(uint32_t dt_ms)
{
    if (dt_ms > 154u) {
        dt_ms = 154u;
    }
    return (uint8_t)(127u - dt_ms / 2u);     /* 127 fast .. 50 slow */
}

void strum_move(strum_t *s, voices_t *vs, uint8_t pos, uint32_t now_ms)
{
    s->pos = pos;
    if (s->n == 0) {
        return;
    }
    int z = zone_of(s, s->zone, pos);
    if (s->zone < 0) {
        s->zone = z;            /* first sight of this chord: no pluck */
        return;
    }
    if (z == s->zone) {
        return;
    }

    int step = (z > s->zone) ? 1 : -1;
    int count = (z - s->zone) * step;
    uint8_t vel = speed_velocity((uint32_t)(now_ms - s->last_pluck_ms) /
                                 (uint32_t)(count > 0 ? count : 1));
    /* up from zone a to b plucks strings a .. b-1; down plucks a-1 .. b */
    int first = (step > 0) ? s->zone : s->zone - 1;
    for (int i = 0; i < count && i < STRUM_MAX_PER_PASS; i++) {
        int k = first + i * step;
        if (k >= 0 && k < s->n) {
            voices_on(vs, s->strings[k], vel, OWN_STRUM, now_ms, 0);
        }
    }
    s->zone = z;
    s->last_pluck_ms = now_ms;
}
