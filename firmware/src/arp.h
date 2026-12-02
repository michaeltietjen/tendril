/* PURE. Arpeggiator for STRUM mode.
 *
 * With a chord selected (held, or latched), the arp plays the chord's
 * strings one at a time at a tempo-synced rate instead of waiting for the
 * strum fader. The strings are the same ones the strummer uses, so SPREAD
 * (F2) still sets how many octaves it climbs. */
#ifndef SP1_ARP_H
#define SP1_ARP_H

#include <stdbool.h>
#include <stdint.h>
#include "voices.h"

enum { ARP_OFF = 0, ARP_UP, ARP_DOWN, ARP_UPDOWN, ARP_RANDOM, ARP_PATTERNS };

#define ARP_RATES    6       /* 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 */
#define ARP_GATE_PCT 75
#define ARP_VEL      96
#define ARP_ACCENT   118     /* first note of each cycle */

typedef struct {
    uint8_t  pattern;        /* ARP_* */
    uint8_t  rate;           /* 0..ARP_RATES-1, slow to fast */
    bool     running;
    int      idx;            /* next string to play */
    int      dir;            /* +1 / -1 for up-down */
    uint32_t next_ms;
    uint32_t rng;
} arp_t;

void arp_init(arp_t *a, uint32_t seed);

/* Cycle off -> up -> down -> up-down -> random -> off. */
void arp_next_pattern(arp_t *a);
void arp_set_rate_pos(arp_t *a, uint8_t pos);      /* from a fader, 0..127 */
uint32_t arp_step_ms(const arp_t *a, uint16_t bpm);

/* Begin from the first note of the pattern now. */
void arp_start(arp_t *a, uint32_t now_ms);
void arp_stop(arp_t *a, voices_t *vs);

/* Play the next note when it is due. strings[] ascending, n >= 1. */
void arp_tick(arp_t *a, voices_t *vs, const uint8_t *strings, int n,
              uint16_t bpm, uint32_t now_ms);

#endif /* SP1_ARP_H */
