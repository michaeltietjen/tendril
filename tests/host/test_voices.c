#include "voices.h"
#include "rec.h"
#include "test_util.h"

static rec_t R;

static void test_on_off(void)
{
    voices_t v; rec_clear(&R);
    voices_init(&v, 0, 8, rec_out, &R);
    voices_on(&v, 60, 100, OWN_GLIDE, 0, 0);
    CHECK_EQ(R.n, 1); CHECK_EQ(R.m[0].s, 0x90); CHECK_EQ(R.m[0].d1, 60);
    voices_off(&v, 60);
    CHECK_EQ(R.m[1].s, 0x80);
    voices_off(&v, 60);             /* not sounding: nothing */
    CHECK_EQ(R.n, 2);
}

static void test_cap_steals_oldest(void)
{
    voices_t v; rec_clear(&R);
    voices_init(&v, 0, 8, rec_out, &R);
    for (int i = 0; i < 10; i++) voices_on(&v, (uint8_t)(60 + i), 100, OWN_STRUM, (uint32_t)i, 0);
    CHECK_EQ(voices_count(&v), 8);
    CHECK(!voices_is_on(&v, 60));
    CHECK(!voices_is_on(&v, 61));
    CHECK(voices_is_on(&v, 69));
    CHECK(rec_max_poly(&R) <= 8);
}

static void test_restrike_same_note(void)
{
    voices_t v; rec_clear(&R);
    voices_init(&v, 0, 8, rec_out, &R);
    voices_on(&v, 60, 100, OWN_STRUM, 0, 0);
    voices_on(&v, 60, 100, OWN_STRUM, 1, 0);
    CHECK_EQ(voices_count(&v), 1);
    CHECK_EQ(R.n, 3);   /* on, off, on */
    CHECK_EQ(R.m[1].s, 0x80);
}

static void test_timed_release(void)
{
    voices_t v; rec_clear(&R);
    voices_init(&v, 0, 8, rec_out, &R);
    voices_on(&v, 64, 100, OWN_GEN, 1000, 100);
    voices_tick(&v, 1099);
    CHECK(voices_is_on(&v, 64));
    voices_tick(&v, 1100);
    CHECK(!voices_is_on(&v, 64));
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_timed_release_wraps(void)
{
    voices_t v; rec_clear(&R);
    voices_init(&v, 0, 8, rec_out, &R);
    voices_on(&v, 64, 100, OWN_GEN, 0xFFFFFFF0u, 100);
    voices_tick(&v, 0x10u);
    CHECK(voices_is_on(&v, 64));
    voices_tick(&v, 0x60u);
    CHECK(!voices_is_on(&v, 64));
}

static void test_owner_and_panic(void)
{
    voices_t v; rec_clear(&R);
    voices_init(&v, 2, 8, rec_out, &R);
    voices_on(&v, 60, 100, OWN_STRUM, 0, 0);
    voices_on(&v, 62, 100, OWN_GLIDE, 0, 0);
    voices_off_owner(&v, OWN_STRUM);
    CHECK(!voices_is_on(&v, 60));
    CHECK(voices_is_on(&v, 62));
    voices_all_off(&v);
    CHECK_EQ(voices_count(&v), 0);
    CHECK(rec_has_cc(&R, 123, 0));
    CHECK_EQ(R.m[R.n - 1].s, 0xB2);    /* channel 3 */
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_velocity_zero_is_not_off(void)
{
    voices_t v; rec_clear(&R);
    voices_init(&v, 0, 8, rec_out, &R);
    voices_on(&v, 60, 0, OWN_GEN, 0, 0);
    CHECK_EQ(R.m[0].d2, 1);
}

int main(void)
{
    RUN(test_on_off);
    RUN(test_cap_steals_oldest);
    RUN(test_restrike_same_note);
    RUN(test_timed_release);
    RUN(test_timed_release_wraps);
    RUN(test_owner_and_panic);
    RUN(test_velocity_zero_is_not_off);
    TEST_MAIN_END();
}
