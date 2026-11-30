/* The transmit layer above both sinks (TRS jack + USB MIDI).
 *
 * The control loop calls midi_tx_send(), which pushes into the ordered
 * queue (midiq.c) and returns at once; a drain thread sends each message to
 * the TRS jack and to USB MIDI. A 3-byte message is ~1 ms on the 31250 baud
 * wire, so the TRS send itself paces the drain. */
#ifndef SP1_MIDI_TX_H
#define SP1_MIDI_TX_H

#include <stdbool.h>
#include <stdint.h>
#include "midiq.h"

void midi_tx_init(void);
void midi_tx_send(uint8_t status, uint8_t d1, uint8_t d2);

/* Block until the queue is empty and the wire idle, up to timeout_ms.
 * Used before power-off and the bootloader reset so the final Note-Offs
 * actually leave. */
bool midi_tx_idle(uint32_t timeout_ms);

#endif /* SP1_MIDI_TX_H */
