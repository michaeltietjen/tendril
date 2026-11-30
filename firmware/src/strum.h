/* PURE. Chord strummer (Omnichord-style).
 *
 * A chord button selects a diatonic chord. Its tones are laid out as
 * "strings" across 1..4 octaves (the SPREAD fader), spaced evenly along the
 * strum fader like harp strings. Moving the fader across a string plucks
 * it, in the direction of travel, so a fast sweep up plays the chord
 * low-to-high and a sweep down plays it high-to-low.
 * Velocity follows strum speed. Notes ring until the chord changes, the
 * chord is released (when not latched), or SHRUB's voice cap steals them.
 *
 * Without LATCH a chord sounds only while its button is held; with LATCH
 * it stays selected after release. */
#ifndef SP1_STRUM_H
#define SP1_STRUM_H

#include <stdbool.h>
#include <stdint.h>
#include "voices.h"

#define STRUM_MAX_STRINGS  17   /* 4 tones x 4 octaves + top root */
#define STRUM_HYST_PCT     35
#define STRUM_BASE_OCT     3    /* chords start in octave 3 (C3 = 48) */
#define STRUM_MAX_PER_PASS STRUM_MAX_STRINGS  /* a one-pass sweep still plays every string */

typedef struct {
    int      degree;          /* 0..6, -1 = no chord */
    bool     latch;
    bool     held;            /* the selecting button is physically down */
    uint8_t  spread_oct;      /* 1..4 */
    uint8_t  strings[STRUM_MAX_STRINGS];
    uint8_t  n;
    int      zone;            /* -1 = unseeded */
    uint8_t  pos;
    uint32_t last_pluck_ms;
} strum_t;

void strum_init(strum_t *s);

/* Seed the fader position silently (mode entry). */
void strum_seed(strum_t *s, uint8_t pos);

/* A chord button went down: select chord `degree` (0..6). A different chord
 * cuts the strings that are still ringing. */
void strum_chord_press(strum_t *s, voices_t *vs, int degree, int root_pc,
                       int scale, int quality);
/* The chord button came up. Releases the chord unless latched. */
void strum_chord_release(strum_t *s, voices_t *vs, int degree);

void strum_set_latch(strum_t *s, voices_t *vs, bool latch);

/* Rebuild the strings (root/scale/quality/spread changed). Ringing notes
 * keep ringing; the position is re-seeded so nothing plucks by itself. */
void strum_rebuild(strum_t *s, int root_pc, int scale, int quality);

void strum_set_spread(strum_t *s, uint8_t pos, int root_pc, int scale,
                      int quality);

/* A strum-fader move. */
void strum_move(strum_t *s, voices_t *vs, uint8_t pos, uint32_t now_ms);

void strum_silence(strum_t *s, voices_t *vs);

#endif /* SP1_STRUM_H */
