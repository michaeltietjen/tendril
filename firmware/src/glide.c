#include "glide.h"
#include "music.h"

void glide_init(glide_t *g)
{
    g->range_oct    = 2;
    g->base_oct     = GLIDE_OCT_DEFAULT;
    g->hold         = false;
    g->seeded       = false;
    g->zone         = -1;
    g->note         = -1;
    g->pos          = 0;
    g->last_move_ms = 0;
}

void glide_seed(glide_t *g, uint8_t pos)
{
    g->seeded = true;
    g->pos    = pos;
    g->zone   = -1;
}

static int zones(int scale, int range_oct)
{
    /* every scale note in the range, plus the top tonic */
    return music_scale_len(scale) * range_oct + 1;
}

void glide_move(glide_t *g, voices_t *vs, uint8_t pos, int root_pc, int scale,
                uint32_t now_ms)
{
    if (!g->seeded) {
        glide_seed(g, pos);
        return;
    }
    g->pos          = pos;
    g->last_move_ms = now_ms;

    int z = music_zone(g->zone, pos, zones(scale, g->range_oct), GLIDE_HYST_PCT);
    int tonic = 12 * (g->base_oct + 1) + root_pc;
    int note = music_degree_note(tonic, scale, z);

    g->zone = z;
    if (note == g->note) {
        return;
    }
    int old = g->note;
    /* legato: new On before old Off, so SHRUB glides */
    voices_on(vs, (uint8_t)note, GLIDE_VELOCITY, OWN_GLIDE, now_ms, 0);
    if (old >= 0) {
        voices_off(vs, (uint8_t)old);
    }
    g->note = note;
}

void glide_restrike(glide_t *g, voices_t *vs, uint32_t now_ms)
{
    if (g->note >= 0) {
        voices_on(vs, (uint8_t)g->note, GLIDE_VELOCITY, OWN_GLIDE, now_ms, 0);
        g->last_move_ms = now_ms;
    }
}

void glide_silence(glide_t *g, voices_t *vs)
{
    if (g->note >= 0) {
        voices_off(vs, (uint8_t)g->note);
    }
    g->note = -1;
}

void glide_tick(glide_t *g, voices_t *vs, uint32_t now_ms)
{
    if (g->note >= 0 && !voices_is_on(vs, (uint8_t)g->note)) {
        g->note = -1;   /* stolen or panicked elsewhere */
    }
    if (g->note >= 0 && !g->hold &&
        (uint32_t)(now_ms - g->last_move_ms) >= GLIDE_IDLE_RELEASE_MS) {
        glide_silence(g, vs);
    }
}

void glide_set_hold(glide_t *g, voices_t *vs, bool hold, uint32_t now_ms)
{
    g->hold = hold;
    if (!hold) {
        /* releasing HOLD ends a drone now rather than after the idle time */
        if ((uint32_t)(now_ms - g->last_move_ms) >= GLIDE_IDLE_RELEASE_MS / 4) {
            glide_silence(g, vs);
        }
    }
}

void glide_set_range(glide_t *g, uint8_t octaves)
{
    if (octaves < 1) {
        octaves = 1;
    }
    if (octaves > 4) {
        octaves = 4;
    }
    g->range_oct = octaves;
    g->zone      = -1;      /* re-quantise on the next move */
}

void glide_shift_octave(glide_t *g, int dir)
{
    int o = g->base_oct + (dir > 0 ? 1 : -1);
    if (o < GLIDE_OCT_MIN) {
        o = GLIDE_OCT_MIN;
    }
    if (o > GLIDE_OCT_MAX) {
        o = GLIDE_OCT_MAX;
    }
    g->base_oct = (int8_t)o;
}

int glide_quarter(const glide_t *g)
{
    if (g->note < 0) {
        return -1;
    }
    return g->pos >= 96 ? 3 : g->pos / 32;
}
