/* PURE. The SHRUB companion: three modes on one panel, plus the shared
 * root/scale/quality settings and the LED language.
 *
 *   GLIDE  F1 pitch ribbon   F2 GLIDE (CC 5)   F3 CUTOFF (74)  F4 RES (71)
 *   STRUM  F1 strum plate    F2 SPREAD         F3 CUTOFF (74)  F4 RES (71)
 *   GEN    F1 DENSITY        F2 RANGE          F3 RANDOMNESS   F4 REPEAT
 *   (STRUM with the arpeggiator on: F1 sets the arp rate)
 *
 * The full button map is in README.md. Hardware note: each resistor ladder
 * reads ONE button at a time (PLAY+T1..T4 on one, VOL+/-, FWD/RWD on the
 * other), so a chord can be held on one ladder while a button on the other
 * ladder is pressed, but never two buttons of the same ladder.
 *
 * main.c owns the hardware; it feeds button edges, fader moves and MIDI
 * real-time bytes in, and reads LED state out. */
#ifndef SP1_COMPANION_H
#define SP1_COMPANION_H

#include <stdbool.h>
#include <stdint.h>
#include "voices.h"
#include "glide.h"
#include "strum.h"
#include "gen.h"
#include "fx.h"
#include "arp.h"

/* Button ids (both ladders). */
enum {
    BTN_T1 = 0, BTN_T2, BTN_T3, BTN_T4, BTN_PLAY,     /* track ladder */
    BTN_RWD, BTN_VOLDN, BTN_FWD, BTN_VOLUP,           /* vol ladder   */
    BTN_COUNT
};

enum { MODE_GLIDE = 0, MODE_STRUM, MODE_GEN, MODE_COUNT };

/* Knobs pages: dot-dot + PLAY steps through them. While a page is up, the
 * four faders control it instead of the mode; the buttons keep working.
 *   MACROS  F1-F4 = SHRUB MACRO 1-4 (CC 16-19)
 *   SOUND   F1 WT POS A (20), F2 WT POS B (21), F3 reverb (91), F4 delay (94)
 *   FX      F1 echo amount, F2 echo time, F3 LFO depth, F4 LFO rate */
enum { PAGE_MODE = 0, PAGE_MACROS, PAGE_SOUND, PAGE_FX, PAGE_COUNT };

#define COMP_NUM_FADERS   4
#define COMP_CC_GLIDE     5
#define COMP_CC_CUTOFF    74
#define COMP_CC_RES       71
#define COMP_CHANNEL      0      /* MIDI channel 1; SHRUB listens OMNI */
#define COMP_VOICE_CAP    8      /* SHRUB's polyphony */
#define COMP_FLASH_MS     700u
#define COMP_AUDITION_MS  180u

typedef struct {
    uint8_t  mode;
    uint8_t  root_pc;          /* 0..11, C = 0 */
    uint8_t  scale;            /* music.h SCALE_* */
    uint8_t  quality;          /* music.h QUAL_* (strum + gen chords) */
    uint8_t  pos[COMP_NUM_FADERS];
    bool     pos_known[COMP_NUM_FADERS];
    voices_t voices;
    glide_t  glide;
    strum_t  strum;
    gen_t    gen;
    fx_t     fx;
    arp_t    arp;
    uint8_t  page;             /* PAGE_* */
    /* transient LED overlay on the track row */
    uint32_t flash_until;
    uint8_t  flash_mask;       /* bit i = track LED i */
} companion_t;

void comp_init(companion_t *c, midi_out_fn out, void *ctx, uint32_t seed);

/* Latest physical fader position (0..127), every pass, whether it moved or
 * not. Used to seed a mode when it is entered. */
void comp_position(companion_t *c, int fader, uint8_t pos);

/* A fader that MOVED (past the deadband). */
void comp_fader(companion_t *c, int fader, uint8_t pos, uint32_t now_ms);

/* A plain button edge (not a function combo). */
void comp_button(companion_t *c, int btn, bool pressed, uint32_t now_ms);

/* Function (dot-dot) held + a button press. Returns true if it was a combo
 * this layer handles. */
bool comp_func_combo(companion_t *c, int btn, uint32_t now_ms);

void comp_set_mode(companion_t *c, int mode, uint32_t now_ms);

/* Every control pass: timed note-offs, glide release, internal tempo. */
void comp_tick(companion_t *c, uint32_t now_ms);

/* A MIDI real-time byte received over USB. */
void comp_ext_rt(companion_t *c, uint8_t rt, uint32_t now_ms);

/* Note-Off for everything + CC 123 (and SHRUB's CC 5 back to 0 is NOT sent
 * here: panic should not change the patch). */
void comp_panic(companion_t *c);

/* LEDs. centre[i] is 0 off / 1 ghost / 2 on, i = 0 is the TOP LED of the
 * centre column; track[i] is the LED above track button i+1.
 * func_held selects the "settings peek" (scale on the track row, root on
 * the centre column). */
void comp_leds(const companion_t *c, uint32_t now_ms, bool func_held,
               uint8_t centre[4], bool track[4]);

#endif /* SP1_COMPANION_H */
