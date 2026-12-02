#include "strum.h"
#include "music.h"
#include "rec.h"
#include "test_util.h"

static rec_t R;
static voices_t V;
static strum_t S;

static void setup(void)
{
    rec_clear(&R);
    voices_init(&V, 0, 8, rec_out, &R);
    strum_init(&S);
    strum_seed(&S, 0);
}

static void test_strings_layout(void)
{
    setup();
    S.spread_oct = 2;
    strum_chord_press(&S, &V, 0, 0, SCALE_MAJOR, QUAL_TRIAD);   /* C */
    CHECK_EQ(S.n, 7);    /* 3 tones x 2 octaves + top root */
    CHECK_EQ(S.strings[0], 48);
    CHECK_EQ(S.strings[3], 60);
    CHECK_EQ(S.strings[6], 72);
    S.spread_oct = 4;
    strum_rebuild(&S, 0, SCALE_MAJOR, QUAL_SEVENTH);
    CHECK_EQ(S.n, 17);
}

static void test_upstroke_ascending(void)
{
    setup();
    strum_chord_press(&S, &V, 0, 0, SCALE_MAJOR, QUAL_TRIAD);
    strum_move(&S, &V, 0, 0);
    rec_clear(&R);
    for (int p = 0; p <= 127; p += 4) strum_move(&S, &V, (uint8_t)p, (uint32_t)p);
    strum_move(&S, &V, 127, 200);
    CHECK_EQ(rec_count(&R, 0x90), S.n);      /* every string, root first */
    CHECK_EQ(R.m[0].d1, 48);
    int last = -1;
    for (int i = 0; i < R.n; i++) {
        if ((R.m[i].s & 0xF0) == 0x90) { CHECK(R.m[i].d1 > last); last = R.m[i].d1; }
    }
}

static void test_downstroke_descending(void)
{
    setup();
    strum_chord_press(&S, &V, 3, 0, SCALE_MAJOR, QUAL_TRIAD);   /* IV = F */
    strum_move(&S, &V, 127, 0);
    rec_clear(&R);
    for (int p = 127; p >= 0; p -= 5) strum_move(&S, &V, (uint8_t)p, (uint32_t)(1000 - p));
    strum_move(&S, &V, 0, 2000);
    int last = 128, n = 0;
    for (int i = 0; i < R.n; i++) {
        if ((R.m[i].s & 0xF0) == 0x90) { CHECK(R.m[i].d1 < last); last = R.m[i].d1; n++; }
    }
    CHECK_EQ(n, S.n);
    CHECK(rec_max_poly(&R) <= 8);
}

static void test_fast_sweep_jumps_play_in_order(void)
{
    setup();
    strum_chord_press(&S, &V, 0, 0, SCALE_MAJOR, QUAL_TRIAD);
    strum_move(&S, &V, 0, 0);
    rec_clear(&R);
    strum_move(&S, &V, 127, 5);     /* the whole plate in one pass */
    CHECK_EQ(rec_count(&R, 0x90), S.n);
    CHECK(R.m[0].d2 > 110);         /* fast = loud */
}

static void test_no_chord_no_sound(void)
{
    setup();
    for (int p = 0; p < 128; p += 3) strum_move(&S, &V, (uint8_t)p, (uint32_t)p);
    CHECK_EQ(R.n, 0);
}

static void test_release_and_latch(void)
{
    setup();
    strum_chord_press(&S, &V, 4, 0, SCALE_MAJOR, QUAL_TRIAD);
    strum_move(&S, &V, 0, 0);
    strum_move(&S, &V, 127, 10);
    CHECK(voices_count(&V) > 0);
    strum_chord_release(&S, &V, 4);
    CHECK_EQ(voices_count(&V), 0);
    CHECK_EQ(S.degree, -1);

    strum_set_latch(&S, &V, true);
    strum_chord_press(&S, &V, 5, 0, SCALE_MAJOR, QUAL_TRIAD);
    strum_chord_release(&S, &V, 5);
    CHECK_EQ(S.degree, 5);                  /* latched */
    strum_move(&S, &V, 0, 20);
    CHECK(voices_count(&V) > 0);
    strum_set_latch(&S, &V, false);
    CHECK_EQ(voices_count(&V), 0);
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_new_chord_cuts_old(void)
{
    setup();
    strum_chord_press(&S, &V, 0, 0, SCALE_MAJOR, QUAL_TRIAD);
    strum_move(&S, &V, 0, 0);
    strum_move(&S, &V, 127, 10);
    strum_chord_press(&S, &V, 4, 0, SCALE_MAJOR, QUAL_TRIAD);
    CHECK_EQ(voices_count(&V), 0);
}

static void test_spread_change_does_not_pluck(void)
{
    setup();
    strum_chord_press(&S, &V, 0, 0, SCALE_MAJOR, QUAL_TRIAD);
    strum_move(&S, &V, 64, 0);
    rec_clear(&R);
    strum_set_spread(&S, 127, 0, SCALE_MAJOR, QUAL_TRIAD);
    strum_move(&S, &V, 64, 10);
    CHECK_EQ(R.n, 0);
}

static void test_open_voicing_strings_ascend(void)
{
    setup();
    for (int sp = 1; sp <= 4; sp++) {
        S.spread_oct = (uint8_t)sp;
        strum_chord_press(&S, &V, 0, 0, SCALE_MAJOR, QUAL_OPEN);   /* C open */
        CHECK(S.n >= 4);
        for (int i = 1; i < S.n; i++) CHECK(S.strings[i] > S.strings[i - 1]);
    }
    S.spread_oct = 1;
    strum_rebuild(&S, 0, SCALE_MAJOR, QUAL_OPEN);
    CHECK_EQ(S.n, 4);                           /* C3 G3 C4 E4: the top root is already there */
    CHECK_EQ(S.strings[0], 48); CHECK_EQ(S.strings[1], 55);
    CHECK_EQ(S.strings[2], 60); CHECK_EQ(S.strings[3], 64);
}

int main(void)
{
    RUN(test_open_voicing_strings_ascend);
    RUN(test_strings_layout);
    RUN(test_upstroke_ascending);
    RUN(test_downstroke_descending);
    RUN(test_fast_sweep_jumps_play_in_order);
    RUN(test_no_chord_no_sound);
    RUN(test_release_and_latch);
    RUN(test_new_chord_cuts_old);
    RUN(test_spread_change_does_not_pluck);
    TEST_MAIN_END();
}
