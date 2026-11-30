/* PURE. Glide slides: one fader is a pitch ribbon.
 *
 * Moving the ribbon plays the scale note under it. When the note changes
 * the new Note-On goes out BEFORE the old Note-Off (legato), so SHRUB's
 * GLIDE (CC 5) swoops between them instead of re-triggering. A ribbon that
 * stops moving releases its note after GLIDE_IDLE_RELEASE_MS, unless HOLD is
 * on, in which case the last note drones until HOLD is turned off.
 *
 * Range (1..4 octaves) and the bottom octave are set from buttons; the
 * caller sends CC 5 from the glide-amount fader. */
#ifndef SP1_GLIDE_H
#define SP1_GLIDE_H

#include <stdbool.h>
#include <stdint.h>
#include "voices.h"

#define GLIDE_IDLE_RELEASE_MS 1200u
#define GLIDE_HYST_PCT        40
#define GLIDE_VELOCITY        100
#define GLIDE_OCT_MIN         1      /* bottom of the ribbon, MIDI octave */
#define GLIDE_OCT_MAX         6
#define GLIDE_OCT_DEFAULT     3      /* C3 = MIDI 48 */

typedef struct {
    uint8_t  range_oct;     /* 1..4 */
    int8_t   base_oct;      /* GLIDE_OCT_MIN..MAX */
    bool     hold;
    bool     seeded;
    int      zone;          /* -1 = none */
    int      note;          /* sounding note, -1 = silent */
    uint8_t  pos;           /* last ribbon position 0..127 */
    uint32_t last_move_ms;
} glide_t;

void glide_init(glide_t *g);

/* Forget the ribbon position (call on mode entry), then seed it silently. */
void glide_seed(glide_t *g, uint8_t pos);

/* A ribbon move. root_pc 0..11, scale per music.h. */
void glide_move(glide_t *g, voices_t *vs, uint8_t pos, int root_pc, int scale,
                uint32_t now_ms);

/* Re-strike the sounding note (articulate without moving). */
void glide_restrike(glide_t *g, voices_t *vs, uint32_t now_ms);

void glide_tick(glide_t *g, voices_t *vs, uint32_t now_ms);

void glide_set_hold(glide_t *g, voices_t *vs, bool hold, uint32_t now_ms);
void glide_set_range(glide_t *g, uint8_t octaves);
void glide_shift_octave(glide_t *g, int dir);

/* Stop the sounding note (mode change, panic). */
void glide_silence(glide_t *g, voices_t *vs);

/* Ribbon quarter (0..3) of the sounding note, or -1. For the LEDs. */
int  glide_quarter(const glide_t *g);

#endif /* SP1_GLIDE_H */
