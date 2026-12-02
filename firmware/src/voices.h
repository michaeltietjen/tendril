/* PURE. Every note this firmware sounds goes through here, so it can always
 * be turned off again.
 *
 *  - Caps polyphony (SHRUB plays 8 voices). Starting a note when the table is
 *    full first sends Note-Off for the OLDEST sounding note (voice stealing).
 *  - Optional timed release: a note started with dur_ms > 0 gets its
 *    Note-Off from voices_tick() once that time has passed.
 *  - Notes are tagged with an owner (the mode that started them) so a mode
 *    can release only its own notes.
 *  - voices_all_off() sends Note-Off for everything it knows about AND
 *    CC 123 (All Notes Off), as a belt-and-braces panic.
 *
 * Output goes through a callback, so this is host-testable. */
#ifndef SP1_VOICES_H
#define SP1_VOICES_H

#include <stdbool.h>
#include <stdint.h>

#define VOICES_MAX 8

enum { OWN_NONE = 0, OWN_GLIDE, OWN_STRUM, OWN_GEN, OWN_PREVIEW, OWN_ARP, OWN_ECHO };

/* Raw channel message out: status already includes the channel. */
typedef void (*midi_out_fn)(uint8_t status, uint8_t d1, uint8_t d2, void *ctx);

/* Optional observer of every note started (used by the MIDI echo). */
typedef void (*voice_hook_fn)(void *hctx, uint8_t note, uint8_t vel,
                              uint8_t owner, uint32_t now_ms);

typedef struct {
    uint8_t  active;
    uint8_t  note;
    uint8_t  owner;
    uint32_t seq;      /* start order, for stealing the oldest */
    uint32_t off_at;   /* ms; meaningful only when timed */
    uint8_t  timed;
} voice_t;

typedef struct {
    voice_t     v[VOICES_MAX];
    uint8_t     cap;       /* 1..VOICES_MAX */
    uint8_t     channel;   /* 0..15 (MIDI channel 1 = 0) */
    uint32_t    seq;
    midi_out_fn out;
    void       *ctx;
    voice_hook_fn hook;    /* may be NULL */
    void       *hctx;
} voices_t;

void voices_init(voices_t *vs, uint8_t channel, uint8_t cap,
                 midi_out_fn out, void *ctx);

/* Start a note. If the same note is already sounding it is re-struck (Off
 * then On). dur_ms == 0 means held until released. */
void voices_on(voices_t *vs, uint8_t note, uint8_t vel, uint8_t owner,
               uint32_t now_ms, uint32_t dur_ms);

/* Like voices_on, but never steals a note it doesn't own: when the table is
 * full it may only replace the oldest note of the same owner, and otherwise
 * drops the note. If the note is already sounding under another owner it is
 * re-plucked in place (owner and timing kept), except glide and audition
 * notes, which are left alone. Used for echo repeats, so echoes never cut a
 * held note short. Returns true if anything was played. */
bool voices_on_soft(voices_t *vs, uint8_t note, uint8_t vel, uint8_t owner,
                    uint32_t now_ms, uint32_t dur_ms);

/* Release one note (any owner). No-op if it is not sounding. */
void voices_off(voices_t *vs, uint8_t note);

void voices_off_owner(voices_t *vs, uint8_t owner);

/* Send the due timed Note-Offs. Call every control pass. */
void voices_tick(voices_t *vs, uint32_t now_ms);

/* Note-Off for every sounding note, then CC 123 on the channel. */
void voices_all_off(voices_t *vs);

int  voices_count(const voices_t *vs);
int  voices_count_owner(const voices_t *vs, uint8_t owner);
bool voices_is_on(const voices_t *vs, uint8_t note);

/* Send a Control Change on the voices' channel. */
void voices_cc(voices_t *vs, uint8_t cc, uint8_t value);

#endif /* SP1_VOICES_H */
