#include "anim.h"

static void clear(uint8_t centre[4], bool track[4])
{
    for (int i = 0; i < 4; i++) {
        centre[i] = 0;
        track[i]  = false;
    }
}

/* ---- power on: grow ---------------------------------------------------
 *    0..  560  the tip climbs bottom to top, 140 ms a step, the stem it
 *              leaves behind glowing in ghost
 *  560..  880  the track row unfurls from the middle: T2+T3, then T1+T4;
 *              the whole stem is lit
 *  880.. 1000  everything full
 * 1000.. 1150  everything ghost: the fade into the mode display */
#define GROW_STEP   140u
#define GROW_CLIMB  (4u * GROW_STEP)
#define GROW_INNER  GROW_CLIMB
#define GROW_OUTER  (GROW_CLIMB + 160u)
#define GROW_FADE   1000u

bool anim_boot(uint32_t t, uint8_t centre[4], bool track[4])
{
    clear(centre, track);
    if (t >= ANIM_BOOT_MS) {
        return false;
    }
    if (t >= GROW_FADE) {
        for (int i = 0; i < 4; i++) {
            centre[i] = 1;
        }
        return true;
    }
    if (t < GROW_CLIMB) {
        int tip = 3 - (int)(t / GROW_STEP);          /* 3 = bottom .. 0 = top */
        centre[tip] = 2;
        for (int i = tip + 1; i < 4; i++) {
            centre[i] = 1;
        }
        return true;
    }
    for (int i = 0; i < 4; i++) {
        centre[i] = 2;
    }
    if (t >= GROW_INNER) {
        track[1] = track[2] = true;
    }
    if (t >= GROW_OUTER) {
        track[0] = track[3] = true;
    }
    return true;
}

/* ---- power off: wilt --------------------------------------------------
 *    0..  120  everything full
 *  120         the outer track LEDs fold in
 *  240         the inner ones follow
 *  240..  760  the column drains top to bottom: each LED dims to ghost,
 *              then goes out 60 ms later, 120 ms apart; the bottom one
 *              lingers longest */
#define WILT_FOLD_OUTER 120u
#define WILT_FOLD_INNER 240u
#define WILT_DRAIN      240u
#define WILT_STEP       120u
#define WILT_GHOST       60u

bool anim_off(uint32_t t, uint8_t centre[4], bool track[4])
{
    clear(centre, track);
    if (t >= ANIM_OFF_MS) {
        return false;
    }
    track[0] = track[3] = t < WILT_FOLD_OUTER;
    track[1] = track[2] = t < WILT_FOLD_INNER;
    for (int i = 0; i < 4; i++) {
        uint32_t dim_at = WILT_DRAIN + (uint32_t)i * WILT_STEP;
        uint32_t off_at = dim_at + WILT_GHOST + (i == 3 ? 100u : 0u);
        centre[i] = t < dim_at ? 2 : t < off_at ? 1 : 0;
    }
    return true;
}

/* ---- the power-hold countdown ----------------------------------------- */
void anim_countdown(uint32_t t, uint32_t span, uint8_t centre[4], bool track[4])
{
    clear(centre, track);
    if (span == 0u) {
        span = 1u;
    }
    if (t > span) {
        t = span;
    }
    int lit = 4 - (int)((t * 4u) / span);            /* 4 .. 0 */
    for (int i = 0; i < lit && i < 4; i++) {
        track[i] = true;
    }
    /* the column pulses ghost/on twice a second: "something is coming" */
    uint8_t pulse = ((t / 250u) & 1u) ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        centre[i] = pulse;
    }
}
