/* PURE. MIDI effects that run on top of the three modes.
 *
 * ECHO: every note Strum, Gen or the arpeggiator starts is repeated 1-4
 * times at a tempo-synced interval, each repeat quieter, like a delay
 * pedal made of notes. Glide is not echoed (it would smear its slides).
 * Repeats only use spare voices (voices_on_soft), so an echo never cuts a
 * note you are holding.
 *
 * LFO: a tempo-synced triangle wave on SHRUB's cutoff (CC 74), centred on
 * the cutoff fader's last position, so the sound moves on its own.
 *
 * All timing is in milliseconds from a BPM the caller supplies. */
#ifndef SP1_FX_H
#define SP1_FX_H

#include <stdbool.h>
#include <stdint.h>
#include "voices.h"

#define ECHO_MAX_PENDING  32
#define ECHO_OFF_BELOW    8      /* amount under this = echo off */
#define ECHO_TIMES        5      /* 1/16, 1/8T, 1/8, dotted 1/8, 1/4 */
#define LFO_OFF_BELOW     8      /* depth under this = LFO off */
#define LFO_RATES         6      /* 4 bars .. 1/8 */
#define LFO_MIN_GAP_MS    15u    /* at most ~66 CC 74 messages a second */
#define LFO_CC            74

typedef struct {
    uint32_t at;
    uint8_t  note;
    uint8_t  vel;
} echo_ev_t;

typedef struct {
    /* echo */
    uint8_t   echo_amount;     /* 0..127: repeats and feedback together */
    uint8_t   echo_time;       /* 0..ECHO_TIMES-1 */
    echo_ev_t q[ECHO_MAX_PENDING];
    uint8_t   qn;
    /* lfo */
    uint8_t   lfo_depth;       /* 0..127 */
    uint8_t   lfo_rate;        /* 0..LFO_RATES-1, slow to fast */
    uint8_t   centre;          /* the cutoff the wave swings around */
    int       last_sent;       /* last LFO CC value, -1 = idle */
    uint32_t  last_ms;
    uint32_t  t0;              /* phase origin */
} fx_t;

void fx_init(fx_t *fx);

/* Echo */
bool    echo_on(const fx_t *fx);
uint8_t echo_repeats(const fx_t *fx);              /* 0 when off */
uint32_t echo_interval_ms(const fx_t *fx, uint16_t bpm);
/* A note just started: queue its repeats. */
void echo_note(fx_t *fx, uint8_t note, uint8_t vel, uint8_t owner,
               uint16_t bpm, uint32_t now_ms);
/* Play the repeats that are due. */
void echo_tick(fx_t *fx, voices_t *vs, uint16_t bpm, uint32_t now_ms);
void echo_clear(fx_t *fx);

/* LFO */
bool     lfo_on(const fx_t *fx);
uint32_t lfo_period_ms(const fx_t *fx, uint16_t bpm);
/* The wave's value right now (0..127), whether or not it is sent. */
int      lfo_value(const fx_t *fx, uint16_t bpm, uint32_t now_ms);
/* Send CC 74 when the wave has moved. When the LFO is switched off, sends
 * the centre once so the filter comes back to where the fader is. */
void     lfo_tick(fx_t *fx, voices_t *vs, uint16_t bpm, uint32_t now_ms);
void     lfo_set_centre(fx_t *fx, uint8_t centre);

#endif /* SP1_FX_H */
