#include "voices.h"

static void send_off(voices_t *vs, voice_t *v)
{
    vs->out((uint8_t)(0x80u | vs->channel), v->note, 0, vs->ctx);
    v->active = 0;
}

void voices_init(voices_t *vs, uint8_t channel, uint8_t cap,
                 midi_out_fn out, void *ctx)
{
    for (int i = 0; i < VOICES_MAX; i++) {
        vs->v[i].active = 0;
    }
    vs->cap     = (cap < 1) ? 1 : (cap > VOICES_MAX ? VOICES_MAX : cap);
    vs->channel = channel & 0x0Fu;
    vs->seq     = 0;
    vs->out     = out;
    vs->ctx     = ctx;
    vs->hook    = 0;
    vs->hctx    = 0;
}

static voice_t *find(voices_t *vs, uint8_t note)
{
    for (int i = 0; i < VOICES_MAX; i++) {
        if (vs->v[i].active && vs->v[i].note == note) {
            return &vs->v[i];
        }
    }
    return 0;
}

void voices_on(voices_t *vs, uint8_t note, uint8_t vel, uint8_t owner,
               uint32_t now_ms, uint32_t dur_ms)
{
    note &= 0x7Fu;
    if (vel == 0) {
        vel = 1;        /* velocity 0 would be a Note-Off */
    }
    if (vel > 127) {
        vel = 127;
    }

    voice_t *slot = find(vs, note);
    if (slot) {
        send_off(vs, slot);   /* re-strike */
    } else {
        int used = voices_count(vs);
        if (used >= vs->cap) {
            /* steal the oldest */
            voice_t *old = 0;
            for (int i = 0; i < VOICES_MAX; i++) {
                if (vs->v[i].active &&
                    (!old || (int32_t)(vs->v[i].seq - old->seq) < 0)) {
                    old = &vs->v[i];
                }
            }
            if (old) {
                send_off(vs, old);
                slot = old;
            }
        }
        if (!slot) {
            for (int i = 0; i < VOICES_MAX; i++) {
                if (!vs->v[i].active) {
                    slot = &vs->v[i];
                    break;
                }
            }
        }
    }
    if (!slot) {
        return;     /* unreachable: cap <= VOICES_MAX */
    }

    slot->active = 1;
    slot->note   = note;
    slot->owner  = owner;
    slot->seq    = ++vs->seq;
    slot->timed  = dur_ms > 0;
    slot->off_at = now_ms + dur_ms;
    vs->out((uint8_t)(0x90u | vs->channel), note, vel, vs->ctx);
    if (vs->hook) {
        vs->hook(vs->hctx, note, vel, owner, now_ms);
    }
}

bool voices_on_soft(voices_t *vs, uint8_t note, uint8_t vel, uint8_t owner,
                    uint32_t now_ms, uint32_t dur_ms)
{
    voice_t *same = find(vs, note & 0x7Fu);

    if (same && same->owner != owner) {
        /* The note is already sounding (a held strum string, say). MIDI can't
         * stack it, so re-pluck it in place: Off then On at the new velocity,
         * keeping its owner and timing, so it still ends when its owner says.
         * Glide and auditions are never touched. */
        if (same->owner == OWN_GLIDE || same->owner == OWN_PREVIEW) {
            return false;
        }
        if (vel == 0) {
            vel = 1;
        }
        vs->out((uint8_t)(0x80u | vs->channel), same->note, 0, vs->ctx);
        vs->out((uint8_t)(0x90u | vs->channel), same->note, vel > 127 ? 127 : vel,
                vs->ctx);
        (void)now_ms;
        (void)dur_ms;
        return true;
    }
    if (!same && voices_count(vs) >= vs->cap) {
        voice_t *old = 0;
        for (int i = 0; i < VOICES_MAX; i++) {
            if (vs->v[i].active && vs->v[i].owner == owner &&
                (!old || (int32_t)(vs->v[i].seq - old->seq) < 0)) {
                old = &vs->v[i];
            }
        }
        if (!old) {
            return false;
        }
        send_off(vs, old);
    }
    voices_on(vs, note, vel, owner, now_ms, dur_ms);
    return true;
}

void voices_off(voices_t *vs, uint8_t note)
{
    voice_t *v = find(vs, note & 0x7Fu);
    if (v) {
        send_off(vs, v);
    }
}

void voices_off_owner(voices_t *vs, uint8_t owner)
{
    for (int i = 0; i < VOICES_MAX; i++) {
        if (vs->v[i].active && vs->v[i].owner == owner) {
            send_off(vs, &vs->v[i]);
        }
    }
}

void voices_tick(voices_t *vs, uint32_t now_ms)
{
    for (int i = 0; i < VOICES_MAX; i++) {
        voice_t *v = &vs->v[i];
        if (v->active && v->timed && (int32_t)(now_ms - v->off_at) >= 0) {
            send_off(vs, v);
        }
    }
}

void voices_all_off(voices_t *vs)
{
    for (int i = 0; i < VOICES_MAX; i++) {
        if (vs->v[i].active) {
            send_off(vs, &vs->v[i]);
        }
    }
    voices_cc(vs, 123, 0);
}

int voices_count(const voices_t *vs)
{
    int n = 0;
    for (int i = 0; i < VOICES_MAX; i++) {
        n += vs->v[i].active ? 1 : 0;
    }
    return n;
}

int voices_count_owner(const voices_t *vs, uint8_t owner)
{
    int n = 0;
    for (int i = 0; i < VOICES_MAX; i++) {
        n += (vs->v[i].active && vs->v[i].owner == owner) ? 1 : 0;
    }
    return n;
}

bool voices_is_on(const voices_t *vs, uint8_t note)
{
    for (int i = 0; i < VOICES_MAX; i++) {
        if (vs->v[i].active && vs->v[i].note == note) {
            return true;
        }
    }
    return false;
}

void voices_cc(voices_t *vs, uint8_t cc, uint8_t value)
{
    vs->out((uint8_t)(0xB0u | vs->channel), cc & 0x7Fu, value & 0x7Fu, vs->ctx);
}
