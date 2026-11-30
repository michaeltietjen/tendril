/* PURE. The transmit FIFO between the control loop and the MIDI wire.
 *
 * Unlike sp1-remote's queue (which coalesced EVERYTHING by (channel, cc) and
 * so could not carry notes), this keeps strict order for notes and only
 * coalesces Control Changes: a CC whose (channel, number) is already
 * waiting has its value replaced in place, so a fast fader sweep costs one
 * message per drain without reordering anything around it.
 *
 * If the queue is ever full, a Note-Off cancels a still-queued Note-On for
 * the same note instead of being dropped, so nothing is left hanging.
 *
 * NOT thread-safe by itself; midi_tx.c holds a mutex around it. */
#ifndef SP1_MIDIQ_H
#define SP1_MIDIQ_H

#include <stdbool.h>
#include <stdint.h>

#define MIDIQ_MAX 64

typedef struct {
    uint8_t status;
    uint8_t d1;
    uint8_t d2;
    uint8_t len;     /* 1..3 bytes on the wire */
} midi_msg_t;

typedef struct {
    midi_msg_t item[MIDIQ_MAX];
    uint8_t    head;
    uint8_t    count;
} midiq_t;

void    midiq_init(midiq_t *q);
bool    midiq_push(midiq_t *q, midi_msg_t m);
bool    midiq_pop(midiq_t *q, midi_msg_t *out);
uint8_t midiq_count(const midiq_t *q);

/* Length of a channel message from its status byte (2 for program change
 * and channel pressure, 3 otherwise, 1 for real-time). */
uint8_t midi_msg_len(uint8_t status);

#endif /* SP1_MIDIQ_H */
