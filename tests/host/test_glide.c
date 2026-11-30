#include "glide.h"
#include "music.h"
#include "rec.h"
#include "test_util.h"

static rec_t R;
static voices_t V;
static glide_t G;

static void setup(void)
{
    rec_clear(&R);
    voices_init(&V, 0, 8, rec_out, &R);
    glide_init(&G);
}

static void test_seed_is_silent(void)
{
    setup();
    glide_move(&G, &V, 40, 0, SCALE_MAJOR, 0);
    CHECK_EQ(R.n, 0);
    glide_move(&G, &V, 41, 0, SCALE_MAJOR, 10);
    CHECK_EQ(rec_count(&R, 0x90), 1);
}

static void test_bottom_is_tonic(void)
{
    setup();
    glide_seed(&G, 0);
    glide_move(&G, &V, 0, 2, SCALE_MAJOR, 0);           /* D major */
    CHECK_EQ(R.m[0].d1, 12 * (GLIDE_OCT_DEFAULT + 1) + 2);
}

static void test_legato_on_before_off(void)
{
    setup();
    glide_seed(&G, 0);
    glide_move(&G, &V, 0, 0, SCALE_MAJOR, 0);
    rec_clear(&R);
    glide_move(&G, &V, 40, 0, SCALE_MAJOR, 10);
    CHECK_EQ(R.n, 2);
    CHECK_EQ(R.m[0].s & 0xF0, 0x90);     /* new note first */
    CHECK_EQ(R.m[1].s & 0xF0, 0x80);     /* then the old one off */
    CHECK_EQ(R.m[1].d1, 48);
}

static void test_in_scale(void)
{
    setup();
    glide_seed(&G, 0);
    glide_set_range(&G, 4);
    for (int p = 0; p < 128; p++) glide_move(&G, &V, (uint8_t)p, 0, SCALE_MAJOR, (uint32_t)p);
    static const int pcs[7] = {0, 2, 4, 5, 7, 9, 11};
    for (int i = 0; i < R.n; i++) {
        if ((R.m[i].s & 0xF0) != 0x90) continue;
        int pc = R.m[i].d1 % 12, ok = 0;
        for (int k = 0; k < 7; k++) ok |= (pcs[k] == pc);
        CHECK(ok);
    }
    /* a full sweep over 4 octaves visits all 29 notes */
    CHECK_EQ(rec_count(&R, 0x90), 29);   /* every note of the 4 octaves, top tonic included */
}

static void test_no_chatter_at_rest(void)
{
    setup();
    glide_seed(&G, 0);
    glide_move(&G, &V, 30, 0, SCALE_MAJOR, 0);
    /* jitter of +-2 around a position */
    int before = R.n;
    for (int i = 0; i < 50; i++) {
        glide_move(&G, &V, (uint8_t)(30 + (i % 2 ? 2 : -2)), 0, SCALE_MAJOR, (uint32_t)i);
    }
    CHECK(R.n - before <= 2);     /* at most one change, never back-and-forth */
}

static void test_idle_release_and_hold(void)
{
    setup();
    glide_seed(&G, 0);
    glide_move(&G, &V, 50, 0, SCALE_MAJOR, 1000);
    glide_tick(&G, &V, 1000 + GLIDE_IDLE_RELEASE_MS - 1);
    CHECK_EQ(voices_count(&V), 1);
    glide_tick(&G, &V, 1000 + GLIDE_IDLE_RELEASE_MS);
    CHECK_EQ(voices_count(&V), 0);
    CHECK_EQ(rec_hanging(&R), 0);

    glide_set_hold(&G, &V, true, 5000);
    glide_move(&G, &V, 70, 0, SCALE_MAJOR, 5000);
    glide_tick(&G, &V, 60000);
    CHECK_EQ(voices_count(&V), 1);           /* drone */
    glide_set_hold(&G, &V, false, 60000);
    CHECK_EQ(voices_count(&V), 0);
}

static void test_octave_limits(void)
{
    setup();
    for (int i = 0; i < 10; i++) glide_shift_octave(&G, 1);
    CHECK_EQ(G.base_oct, GLIDE_OCT_MAX);
    for (int i = 0; i < 10; i++) glide_shift_octave(&G, -1);
    CHECK_EQ(G.base_oct, GLIDE_OCT_MIN);
}

int main(void)
{
    RUN(test_seed_is_silent);
    RUN(test_bottom_is_tonic);
    RUN(test_legato_on_before_off);
    RUN(test_in_scale);
    RUN(test_no_chatter_at_rest);
    RUN(test_idle_release_and_hold);
    RUN(test_octave_limits);
    TEST_MAIN_END();
}
