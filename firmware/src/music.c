#include "music.h"

typedef struct {
    uint8_t len;
    uint8_t step[7];     /* semitones above the tonic */
    uint8_t chord_scale; /* heptatonic parent for chords */
} scale_def_t;

static const scale_def_t SCALES[SCALE_COUNT] = {
    [SCALE_MAJOR]      = { 7, { 0, 2, 4, 5, 7, 9, 11 }, SCALE_MAJOR },
    [SCALE_MINOR]      = { 7, { 0, 2, 3, 5, 7, 8, 10 }, SCALE_MINOR },
    [SCALE_DORIAN]     = { 7, { 0, 2, 3, 5, 7, 9, 10 }, SCALE_DORIAN },
    [SCALE_MIXOLYDIAN] = { 7, { 0, 2, 4, 5, 7, 9, 10 }, SCALE_MIXOLYDIAN },
    [SCALE_LYDIAN]     = { 7, { 0, 2, 4, 6, 7, 9, 11 }, SCALE_LYDIAN },
    [SCALE_HARM_MINOR] = { 7, { 0, 2, 3, 5, 7, 8, 11 }, SCALE_HARM_MINOR },
    [SCALE_MAJ_PENT]   = { 5, { 0, 2, 4, 7, 9 },        SCALE_MAJOR },
    [SCALE_MIN_PENT]   = { 5, { 0, 3, 5, 7, 10 },       SCALE_MINOR },
};

static int clamp_scale(int s)
{
    return (s < 0 || s >= SCALE_COUNT) ? SCALE_MAJOR : s;
}

int music_scale_len(int scale)
{
    return SCALES[clamp_scale(scale)].len;
}

int music_chord_scale(int scale)
{
    return SCALES[clamp_scale(scale)].chord_scale;
}

int music_degree_note(int tonic, int scale, int degree)
{
    const scale_def_t *s = &SCALES[clamp_scale(scale)];
    int len = s->len;
    /* floor division, so degree -1 is the top of the octave below */
    int oct = (degree >= 0) ? degree / len : -((-degree + len - 1) / len);
    int idx = degree - oct * len;
    int n = tonic + 12 * oct + s->step[idx];

    if (n < 0) {
        n = 0;
    }
    if (n > 127) {
        n = 127;
    }
    return n;
}

int music_zone(int cur, int pos, int n, int hyst_pct)
{
    if (n < 1) {
        return -1;
    }
    if (pos < 0) {
        pos = 0;
    }
    if (pos > 127) {
        pos = 127;
    }
    /* position in zone units, x256 fixed point */
    int x = (pos * n * 256) / 128;

    if (cur >= 0 && cur < n) {
        int h  = (256 * hyst_pct) / 100;
        int lo = cur * 256 - h;
        int hi = (cur + 1) * 256 + h;
        if (x >= lo && x < hi) {
            return cur;
        }
    }
    int z = x / 256;
    return z >= n ? n - 1 : z;
}

int music_chord(int tonic, int scale, int degree, int quality, uint8_t *out)
{
    static const int8_t OFFS[QUAL_COUNT][MUSIC_MAX_CHORD] = {
        [QUAL_TRIAD]   = { 0, 2, 4, -1 },
        [QUAL_SEVENTH] = { 0, 2, 4, 6 },
        [QUAL_SUS4]    = { 0, 3, 4, -1 },
        [QUAL_ADD9]    = { 0, 2, 4, 8 },
        [QUAL_OPEN]    = { 0, 4, 7, 9 },
    };
    int cs = music_chord_scale(scale);
    int n = 0;

    if (quality < 0 || quality >= QUAL_COUNT) {
        quality = QUAL_TRIAD;
    }
    for (int i = 0; i < MUSIC_MAX_CHORD; i++) {
        int off = OFFS[quality][i];
        if (off < 0) {
            break;
        }
        out[n++] = (uint8_t)music_degree_note(tonic, cs, degree + off);
    }
    return n;
}
