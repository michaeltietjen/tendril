/* PURE. Generative companion, in the spirit of a small Marbles: the SP-1
 * invents in-key melodies (or chord changes) and SHRUB plays them.
 *
 * Four controls (0..127 each, from the faders):
 *   DENSITY     probability that a step plays a note (chord mode: changes
 *               chord; otherwise the last chord keeps ringing)
 *   RANGE       octave span around the root (chord mode: voicing width)
 *   RANDOMNESS  low: stepwise motion near the last note; middle: weighted
 *               toward chord tones; high: anything in the scale
 *   REPEAT      like Marbles' DEJA VU over a loop of 4/8/16 steps:
 *               down = always new, middle = slowly mutating loop,
 *               up = locked loop. FREEZE locks it regardless.
 *
 * Timing: an internal tempo (tap-tempo-able) unless USB MIDI clock is
 * arriving, in which case steps follow the clock (24 PPQN). */
#ifndef SP1_GEN_H
#define SP1_GEN_H

#include <stdbool.h>
#include <stdint.h>
#include "voices.h"

#define GEN_MAX_LOOP      16
#define GEN_BPM_DEFAULT   100
#define GEN_BPM_MIN       40
#define GEN_BPM_MAX       240
#define GEN_EXT_TIMEOUT_MS 500u   /* no clock for this long = back to internal */
#define GEN_GATE_PCT      60      /* melody note length, % of a step */
#define GEN_CENTER_OCT    4       /* melodies centre on the root in octave 4 */
#define GEN_CHORD_MAX     6
#define GEN_RATES         3

typedef struct {
    int8_t  deg;      /* scale degree relative to the root (melody) or chord degree */
    uint8_t fire;
    uint8_t vel;
} gen_step_t;

typedef struct {
    /* controls */
    uint8_t  density, range, randomness, repeat;
    uint8_t  loop_len;          /* 4, 8 or 16 */
    bool     freeze;
    bool     chord_mode;
    uint8_t  rate_idx;          /* 0 = slowest .. GEN_RATES-1 = fastest */
    /* state */
    bool     running;
    gen_step_t buf[GEN_MAX_LOOP];
    uint16_t filled;            /* bit i: step i has been generated */
    uint8_t  step;
    int      last_deg;
    uint32_t rng;
    uint16_t bpm;
    uint32_t next_ms;
    uint32_t ext_last_ms;
    bool     ext_seen;
    uint8_t  ext_ticks;         /* clock ticks since the last step */
    uint8_t  beat_ticks;        /* clock ticks counted toward a tempo estimate */
    uint32_t beat_t0;
    uint8_t  chord[GEN_CHORD_MAX];
    uint8_t  chord_n;
    uint8_t  centre;            /* chord voicing centre (MIDI note), 0 = unset */
    uint32_t tap_prev_ms;
    uint32_t tap_ivl[3];
    uint8_t  tap_n;
    uint32_t beat_flash_until;
} gen_t;

void gen_init(gen_t *g, uint32_t seed);

void gen_start(gen_t *g, uint32_t now_ms);
/* Stops and releases every generated note (plus CC 123). */
void gen_stop(gen_t *g, voices_t *vs);

void gen_set_loop_len(gen_t *g, uint8_t len);
void gen_set_rate(gen_t *g, int dir);         /* +1 faster, -1 slower */
void gen_set_chord_mode(gen_t *g, voices_t *vs, bool on);
void gen_tap(gen_t *g, uint32_t now_ms);

/* Call every control pass: advances on the internal tempo when no external
 * clock is present, and releases chords when stopped. */
void gen_tick(gen_t *g, voices_t *vs, int root_pc, int scale, int quality,
              uint32_t now_ms);

/* MIDI real-time from USB: 0xF8 clock, 0xFA start, 0xFB continue, 0xFC stop. */
void gen_ext_rt(gen_t *g, voices_t *vs, uint8_t rt, int root_pc, int scale,
                int quality, uint32_t now_ms);

bool gen_ext_active(const gen_t *g, uint32_t now_ms);

/* Note one incoming MIDI clock tick: marks external clock present and, every
 * quarter note (24 ticks), re-measures the tempo into g->bpm, so the echo,
 * LFO and arpeggiator follow an external clock too. Called for every tick
 * in every mode. */
void gen_track_clock(gen_t *g, uint32_t now_ms);
uint32_t gen_step_ms(const gen_t *g);
uint8_t  gen_step_ticks(const gen_t *g);

/* Exposed for tests: advance exactly one step now. */
void gen_do_step(gen_t *g, voices_t *vs, int root_pc, int scale, int quality,
                 uint32_t now_ms);

#endif /* SP1_GEN_H */
