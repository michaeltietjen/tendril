#include "fx.h"
#include "rec.h"
#include "test_util.h"

static rec_t R;
static voices_t V;
static fx_t F;

static void hook(void *h, uint8_t note, uint8_t vel, uint8_t owner, uint32_t now)
{
    echo_note((fx_t *)h, note, vel, owner, 120, now);
}

static void setup(void)
{
    rec_clear(&R);
    voices_init(&V, 0, 8, rec_out, &R);
    fx_init(&F);
    V.hook = hook;
    V.hctx = &F;
}

static void run(uint32_t from, uint32_t to)
{
    for (uint32_t t = from; t <= to; t += 5) {
        voices_tick(&V, t);
        echo_tick(&F, &V, 120, t);
    }
}

static void test_echo_off_by_default(void)
{
    setup();
    voices_on(&V, 60, 100, OWN_STRUM, 0, 100);
    run(0, 3000);
    CHECK_EQ(rec_count(&R, 0x90), 1);
}

static void test_echo_repeats_quieter_in_time(void)
{
    setup();
    F.echo_amount = 127;               /* 4 repeats */
    F.echo_time = 2;                   /* 1/8 at 120 = 250 ms */
    CHECK_EQ(echo_interval_ms(&F, 120), 250);
    CHECK_EQ(echo_repeats(&F), 3 + 1);
    voices_on(&V, 60, 120, OWN_STRUM, 0, 100);
    run(0, 1500);
    CHECK_EQ(rec_count(&R, 0x90), 5);
    int prev = 128;
    for (int i = 0; i < R.n; i++) {
        if ((R.m[i].s & 0xF0) == 0x90) { CHECK(R.m[i].d2 < prev); prev = R.m[i].d2; }
    }
    voices_tick(&V, 5000);
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_glide_not_echoed(void)
{
    setup();
    F.echo_amount = 127;
    voices_on(&V, 60, 100, OWN_GLIDE, 0, 0);
    voices_on(&V, 62, 100, OWN_PREVIEW, 0, 100);
    run(0, 2000);
    CHECK_EQ(rec_count(&R, 0x90), 2);
}

static void test_echo_never_steals_held_notes(void)
{
    setup();
    F.echo_amount = 127;
    for (int i = 0; i < 8; i++) voices_on(&V, (uint8_t)(48 + i), 100, OWN_GEN, 0, 0);
    /* table full of held notes; their echoes must not cut any */
    run(0, 2000);
    for (int i = 0; i < 8; i++) CHECK(voices_is_on(&V, (uint8_t)(48 + i)));
}

static void test_echo_clear(void)
{
    setup();
    F.echo_amount = 127;
    voices_on(&V, 60, 100, OWN_ARP, 0, 50);
    echo_clear(&F);
    run(0, 2000);
    CHECK_EQ(rec_count(&R, 0x90), 1);
}

static void test_lfo_off_sends_nothing(void)
{
    setup();
    for (uint32_t t = 0; t < 2000; t += 5) lfo_tick(&F, &V, 120, t);
    CHECK_EQ(R.n, 0);
}

static void test_lfo_swings_around_centre(void)
{
    setup();
    F.lfo_depth = 127; F.lfo_rate = 2;         /* 1 bar at 120 = 2000 ms */
    lfo_set_centre(&F, 64);
    CHECK_EQ(lfo_period_ms(&F, 120), 2000);
    int lo = 127, hi = 0;
    for (uint32_t t = 0; t < 4000; t += 5) lfo_tick(&F, &V, 120, t);
    for (int i = 0; i < R.n; i++) {
        CHECK_EQ(R.m[i].d1, 74);
        if (R.m[i].d2 < lo) lo = R.m[i].d2;
        if (R.m[i].d2 > hi) hi = R.m[i].d2;
    }
    CHECK(lo <= 5);
    CHECK(hi >= 122);
    CHECK(R.n < 4000 / 15 + 2);               /* rate-limited */
}

static void test_lfo_turn_off_returns_home(void)
{
    setup();
    F.lfo_depth = 100;
    lfo_set_centre(&F, 40);
    for (uint32_t t = 0; t < 700; t += 5) lfo_tick(&F, &V, 120, t);
    F.lfo_depth = 0;
    lfo_tick(&F, &V, 120, 705);
    CHECK_EQ(R.m[R.n - 1].d2, 40);
    int n = R.n;
    lfo_tick(&F, &V, 120, 800);
    CHECK_EQ(R.n, n);
}

static void test_echo_replucks_held_note_in_place(void)
{
    setup();
    F.echo_amount = 127;
    voices_on(&V, 60, 120, OWN_STRUM, 0, 0);       /* held string */
    run(0, 1500);
    CHECK(rec_count(&R, 0x90) > 1);                /* re-plucked by echoes */
    CHECK(voices_is_on(&V, 60));                   /* still held */
    voices_off_owner(&V, OWN_STRUM);               /* chord ends: really ends */
    CHECK_EQ(rec_hanging(&R), 0);
}

int main(void)
{
    RUN(test_echo_replucks_held_note_in_place);
    RUN(test_echo_off_by_default);
    RUN(test_echo_repeats_quieter_in_time);
    RUN(test_glide_not_echoed);
    RUN(test_echo_never_steals_held_notes);
    RUN(test_echo_clear);
    RUN(test_lfo_off_sends_nothing);
    RUN(test_lfo_swings_around_centre);
    RUN(test_lfo_turn_off_returns_home);
    TEST_MAIN_END();
}
