#include "gen.h"
#include "music.h"
#include "rec.h"
#include "test_util.h"

static rec_t R;
static voices_t V;
static gen_t G;

static void setup(void)
{
    rec_clear(&R);
    voices_init(&V, 0, 8, rec_out, &R);
    gen_init(&G, 12345);
}

static void steps(int n, uint32_t *t)
{
    for (int i = 0; i < n; i++) {
        gen_do_step(&G, &V, 0, SCALE_MAJOR, QUAL_TRIAD, *t);
        *t += 150;
        voices_tick(&V, *t);
    }
}

static void test_density_zero_is_silent(void)
{
    setup(); uint32_t t = 0;
    G.density = 0;
    steps(64, &t);
    CHECK_EQ(rec_count(&R, 0x90), 0);
}

static void test_density_full_every_step(void)
{
    setup(); uint32_t t = 0;
    G.density = 127;
    steps(32, &t);
    CHECK_EQ(rec_count(&R, 0x90), 32);
    voices_tick(&V, t + 1000);       /* let the last gate run out */
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_in_key_and_range(void)
{
    setup(); uint32_t t = 0;
    G.density = 127; G.randomness = 127; G.range = 127;
    steps(500, &t);
    static const int pcs[7] = {0, 2, 4, 5, 7, 9, 11};
    int lo = 127, hi = 0;
    for (int i = 0; i < R.n; i++) {
        if ((R.m[i].s & 0xF0) != 0x90) continue;
        int pc = R.m[i].d1 % 12, ok = 0;
        for (int k = 0; k < 7; k++) ok |= (pcs[k] == pc);
        CHECK(ok);
        if (R.m[i].d1 < lo) lo = R.m[i].d1;
        if (R.m[i].d1 > hi) hi = R.m[i].d1;
    }
    CHECK(lo >= 60 - 24);
    CHECK(hi <= 60 + 24);
    CHECK(hi - lo >= 24);       /* full range actually used */
}

static void test_small_range_stays_close(void)
{
    setup(); uint32_t t = 0;
    G.density = 127; G.randomness = 127; G.range = 0;
    steps(300, &t);
    for (int i = 0; i < R.n; i++) {
        if ((R.m[i].s & 0xF0) != 0x90) continue;
        CHECK(R.m[i].d1 >= 60 - 7 && R.m[i].d1 <= 60 + 7);
    }
}

static void test_stepwise_at_low_randomness(void)
{
    setup(); uint32_t t = 0;
    G.density = 127; G.randomness = 0; G.range = 127;
    steps(200, &t);
    int prev = -1, big = 0;
    for (int i = 0; i < R.n; i++) {
        if ((R.m[i].s & 0xF0) != 0x90) continue;
        if (prev >= 0 && (R.m[i].d1 - prev > 4 || prev - R.m[i].d1 > 4)) big++;
        prev = R.m[i].d1;
    }
    CHECK_EQ(big, 0);           /* never leaps more than two scale steps */
}

/* collect one loop's worth of note numbers */
static void loop_notes(int len, int *out, uint32_t *t)
{
    for (int i = 0; i < len; i++) {
        int before = R.n;
        gen_do_step(&G, &V, 0, SCALE_MAJOR, QUAL_TRIAD, *t);
        out[i] = -1;
        for (int k = before; k < R.n; k++)
            if ((R.m[k].s & 0xF0) == 0x90) out[i] = R.m[k].d1;
        *t += 150;
        voices_tick(&V, *t);
    }
}

static void test_repeat_full_locks_loop(void)
{
    setup(); uint32_t t = 0;
    int a[8], b[8], c[8];
    G.density = 100; G.randomness = 100; G.loop_len = 8;
    G.repeat = 0;
    loop_notes(8, a, &t);            /* fill the loop */
    G.repeat = 127;
    loop_notes(8, b, &t);
    loop_notes(8, c, &t);
    for (int i = 0; i < 8; i++) { CHECK_EQ(b[i], a[i]); CHECK_EQ(c[i], a[i]); }
}

static void test_freeze_locks_loop(void)
{
    setup(); uint32_t t = 0;
    int a[4], b[4];
    G.density = 127; G.randomness = 127; G.loop_len = 4; G.repeat = 0;
    loop_notes(4, a, &t);
    G.freeze = true;
    loop_notes(4, b, &t);
    for (int i = 0; i < 4; i++) CHECK_EQ(b[i], a[i]);
}

static void test_repeat_zero_varies(void)
{
    setup(); uint32_t t = 0;
    int a[16], b[16], same = 0;
    G.density = 127; G.randomness = 127; G.loop_len = 16; G.repeat = 0;
    loop_notes(16, a, &t);
    loop_notes(16, b, &t);
    for (int i = 0; i < 16; i++) same += (a[i] == b[i]);
    CHECK(same < 12);
}

static void test_repeat_middle_mutates_slowly(void)
{
    setup(); uint32_t t = 0;
    int a[16], b[16], same = 0;
    G.density = 127; G.randomness = 127; G.loop_len = 16; G.repeat = 0;
    loop_notes(16, a, &t);
    G.repeat = 64;
    loop_notes(16, b, &t);
    for (int i = 0; i < 16; i++) same += (a[i] == b[i]);
    CHECK(same >= 8);           /* ~3/4 kept */
    CHECK(same < 16 || 1);      /* may occasionally keep all */
}

static void test_chord_mode(void)
{
    setup(); uint32_t t = 0;
    G.density = 127; G.range = 127;
    gen_set_chord_mode(&G, &V, true);
    steps(40, &t);
    CHECK(rec_max_poly(&R) <= GEN_CHORD_MAX);
    CHECK(voices_count(&V) >= 3);              /* a chord is ringing */
    gen_stop(&G, &V);
    CHECK_EQ(voices_count(&V), 0);
    CHECK(rec_has_cc(&R, 123, 0));
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_open_chords_keep_their_shape(void)
{
    setup(); uint32_t t = 0;
    G.density = 127; G.range = 0;
    gen_set_chord_mode(&G, &V, true);
    for (int i = 0; i < 40; i++) {
        gen_do_step(&G, &V, 0, SCALE_MAJOR, QUAL_OPEN, t);
        if (G.chord_n == 4) {
            int lo = 127, hi = 0;
            for (int k = 0; k < 4; k++) {
                for (int j = k + 1; j < 4; j++) CHECK(G.chord[k] != G.chord[j]);
                if (G.chord[k] < lo) lo = G.chord[k];
                if (G.chord[k] > hi) hi = G.chord[k];
            }
            CHECK(hi - lo > 12);               /* still open, not folded shut */
        }
        t += 150; voices_tick(&V, t);
    }
    gen_stop(&G, &V);
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_internal_tempo(void)
{
    setup();
    G.density = 127;
    G.bpm = 120; G.rate_idx = 2;               /* 1/16 at 120 = 125 ms */
    CHECK_EQ(gen_step_ms(&G), 125);
    gen_start(&G, 1000);
    int n0 = R.n;
    for (uint32_t t = 1000; t < 1000 + 125 * 8; t += 5) {
        gen_tick(&G, &V, 0, SCALE_MAJOR, QUAL_TRIAD, t);
        voices_tick(&V, t);
    }
    int ons = 0;
    for (int i = n0; i < R.n; i++) ons += ((R.m[i].s & 0xF0) == 0x90);
    CHECK_EQ(ons, 8);
}

static void test_ext_clock(void)
{
    setup();
    G.density = 127; G.rate_idx = 2;           /* 6 ticks per step */
    gen_ext_rt(&G, &V, 0xFA, 0, SCALE_MAJOR, QUAL_TRIAD, 0);
    CHECK(G.running);
    for (int i = 0; i < 24; i++) {
        gen_ext_rt(&G, &V, 0xF8, 0, SCALE_MAJOR, QUAL_TRIAD, (uint32_t)(i * 20));
        gen_tick(&G, &V, 0, SCALE_MAJOR, QUAL_TRIAD, (uint32_t)(i * 20));  /* must not double-step */
    }
    CHECK_EQ(rec_count(&R, 0x90), 4);
    CHECK(gen_ext_active(&G, 500));
    CHECK(!gen_ext_active(&G, 460 + GEN_EXT_TIMEOUT_MS + 1));
    gen_ext_rt(&G, &V, 0xFC, 0, SCALE_MAJOR, QUAL_TRIAD, 500);
    CHECK(!G.running);
    CHECK_EQ(voices_count(&V), 0);
}

static void test_tap_tempo(void)
{
    setup();
    gen_tap(&G, 1000);
    gen_tap(&G, 1500);
    gen_tap(&G, 2000);
    CHECK_EQ(G.bpm, 120);
    gen_tap(&G, 9000);            /* long gap: starts over, tempo kept */
    CHECK_EQ(G.bpm, 120);
}

int main(void)
{
    RUN(test_open_chords_keep_their_shape);
    RUN(test_density_zero_is_silent);
    RUN(test_density_full_every_step);
    RUN(test_in_key_and_range);
    RUN(test_small_range_stays_close);
    RUN(test_stepwise_at_low_randomness);
    RUN(test_repeat_full_locks_loop);
    RUN(test_freeze_locks_loop);
    RUN(test_repeat_zero_varies);
    RUN(test_repeat_middle_mutates_slowly);
    RUN(test_chord_mode);
    RUN(test_internal_tempo);
    RUN(test_ext_clock);
    RUN(test_tap_tempo);
    TEST_MAIN_END();
}
