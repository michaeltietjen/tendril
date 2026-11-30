/* USB MIDI sink and source.
 *
 * OUT: every message the companion sends also goes to USB MIDI, so the
 * whole thing can be watched (or played into a DAW) from a computer.
 * IN: MIDI real-time bytes (clock, start, continue, stop) from the USB host
 * are queued for the control loop, so the generative mode can follow a
 * host's clock. Everything else received is ignored.
 *
 * Built on Zephyr's USB MIDI 2 class (MIDI 1.0 protocol group), as in
 * sp1-remote, whose send path came from ericlewis/sp1-midi (MIT). */
#ifndef SP1_MIDI_USB_H
#define SP1_MIDI_USB_H

#include <stdbool.h>
#include <stdint.h>

void midi_usb_init(void);
void midi_usb_send_msg(uint8_t status, uint8_t d1, uint8_t d2);
bool midi_usb_ready(void);

/* Pop one received real-time byte (0xF8/FA/FB/FC). False when none. */
bool midi_usb_get_rt(uint8_t *rt);

#endif /* SP1_MIDI_USB_H */
