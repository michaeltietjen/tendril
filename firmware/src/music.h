/* PURE. Scales, quantisation and diatonic chords, shared by all three modes
 * (glide slides, chord strummer, generative). No Zephyr headers. */
#ifndef SP1_MUSIC_H
#define SP1_MUSIC_H

#include <stdint.h>

enum {
    SCALE_MAJOR = 0,
    SCALE_MINOR,        /* natural minor (aeolian) */
    SCALE_DORIAN,
    SCALE_MIXOLYDIAN,
    SCALE_LYDIAN,
    SCALE_HARM_MINOR,
    SCALE_MAJ_PENT,
    SCALE_MIN_PENT,
    SCALE_COUNT
};

enum {
    QUAL_TRIAD = 0,     /* 1-3-5          */
    QUAL_SEVENTH,       /* 1-3-5-7        */
    QUAL_SUS4,          /* 1-4-5          */
    QUAL_ADD9,          /* 1-3-5-9        */
    QUAL_OPEN,          /* 1-5-8-10: open, guitar-style voicing */
    QUAL_COUNT
};

#define MUSIC_MAX_CHORD 4

/* Notes per octave in the scale (7, or 5 for the pentatonics). */
int music_scale_len(int scale);

/* The scale's note for a scale DEGREE relative to `tonic` (a MIDI note).
 * Degree 0 is the tonic; negative and >= len degrees wrap into other
 * octaves. The result is clamped to 0..127. */
int music_degree_note(int tonic, int scale, int degree);

/* The heptatonic scale chords are built from. The pentatonics borrow their
 * parent (major pentatonic -> major, minor pentatonic -> minor), so the
 * strummer still gets seven real diatonic chords in those scales. */
int music_chord_scale(int scale);

/* Build the diatonic chord on `degree` (0..6 = I..vii) of `scale`, rooted
 * in the octave of `tonic`, in root position. Writes ascending MIDI notes
 * to out[] and returns how many (3 or 4). */
int music_chord(int tonic, int scale, int degree, int quality, uint8_t *out);

/* Fader position (0..127) -> zone 0..n-1, with hysteresis so a fader resting
 * on a zone boundary does not chatter between two notes. `cur` is the
 * current zone (-1 = none yet); the fader must travel hyst_pct percent of a
 * zone width PAST the boundary before the zone changes. */
int music_zone(int cur, int pos, int n, int hyst_pct);

#endif /* SP1_MUSIC_H */
