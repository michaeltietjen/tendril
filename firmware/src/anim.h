/* Light shows for power on, the power-off countdown and power off.
 *
 * Pure: each frame is a function of the milliseconds since the show began,
 * so main.c just asks for the frame each control pass and the shows are
 * host-tested. Levels match comp_leds(): centre 0 off, 1 ghost, 2 on;
 * centre[0] is the TOP of the column, centre[3] the bottom. Track LEDs are
 * on/off, T1..T4 left to right.
 *
 *   power on   "grow"  : a tendril climbs the centre column from the
 *                        bottom, unfurls across the track row from the
 *                        middle out, then fades into the mode display.
 *   power hold "count" : after a few seconds of holding dot-dot alone, the
 *                        track row counts down; let go to cancel.
 *   power off  "wilt"  : the reverse of grow, the row folds in and the
 *                        column drains to the bottom.
 */
#ifndef TENDRIL_ANIM_H
#define TENDRIL_ANIM_H

#include <stdbool.h>
#include <stdint.h>

#define ANIM_BOOT_MS 1150u
#define ANIM_OFF_MS   760u

/* Each returns true while the show is still running (frame written) and
 * false once it is over (frame is all dark). */
bool anim_boot(uint32_t t_ms, uint8_t centre[4], bool track[4]);
bool anim_off(uint32_t t_ms, uint8_t centre[4], bool track[4]);

/* Countdown over the last `span_ms` of the power hold: t_ms runs 0..span.
 * All four track LEDs lit at the start, one goes out (right to left) each
 * quarter; the centre column breathes in ghost. */
void anim_countdown(uint32_t t_ms, uint32_t span_ms, uint8_t centre[4], bool track[4]);

#endif
