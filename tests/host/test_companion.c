#include "companion.h"
#include "music.h"
#include "rec.h"
#include "test_util.h"

static rec_t R;
static companion_t C;

static void setup(void)
{
    rec_clear(&R);
    comp_init(&C, rec_out, &R, 99);
    for (int i = 0; i < 4; i++) comp_position(&C, i, 64);
    comp_set_mode(&C, MODE_GLIDE, 0);
    rec_clear(&R);
}

static void test_glide_faders(void)
{
    setup();
    comp_fader(&C, 1, 90, 0);
    CHECK(rec_has_cc(&R, COMP_CC_GLIDE, 90));
    comp_fader(&C, 2, 10, 0);
    CHECK(rec_has_cc(&R, COMP_CC_CUTOFF, 10));
    comp_fader(&C, 3, 20, 0);
    CHECK(rec_has_cc(&R, COMP_CC_RES, 20));
    comp_fader(&C, 0, 100, 10);           /* seeded at 64 on entry: plays */
    CHECK_EQ(rec_count(&R, 0x90), 1);
}

static void test_mode_change_all_off(void)
{
    setup();
    comp_fader(&C, 0, 100, 10);
    rec_clear(&R);
    comp_func_combo(&C, BTN_FWD, 20);        /* -> STRUM */
    CHECK_EQ(C.mode, MODE_STRUM);
    CHECK(rec_has_cc(&R, 123, 0));
    CHECK(rec_has_cc(&R, COMP_CC_GLIDE, 0)); /* glide reset leaving GLIDE */
    CHECK_EQ(rec_hanging(&R), 0);
    comp_func_combo(&C, BTN_RWD, 30);        /* back to GLIDE */
    CHECK_EQ(C.mode, MODE_GLIDE);
    CHECK(rec_has_cc(&R, COMP_CC_GLIDE, 64)); /* glide amount re-sent */
    comp_func_combo(&C, BTN_RWD, 40);        /* wraps to GEN */
    CHECK_EQ(C.mode, MODE_GEN);
}

static void test_strum_via_buttons(void)
{
    setup();
    comp_set_mode(&C, MODE_STRUM, 0);
    comp_fader(&C, 0, 0, 0);
    rec_clear(&R);
    comp_button(&C, BTN_RWD, true, 10);      /* V */
    for (int p = 0; p <= 127; p += 8) comp_fader(&C, 0, (uint8_t)p, (uint32_t)(20 + p));
    CHECK(rec_count(&R, 0x90) >= 5);
    CHECK_EQ(R.m[0].d1 % 12, 7);             /* G, the V of C */
    comp_button(&C, BTN_RWD, false, 300);
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_root_and_scale_combos(void)
{
    setup();
    comp_func_combo(&C, BTN_VOLUP, 0);
    CHECK_EQ(C.root_pc, 1);
    comp_func_combo(&C, BTN_VOLDN, 0);
    comp_func_combo(&C, BTN_VOLDN, 0);
    CHECK_EQ(C.root_pc, 11);
    CHECK_EQ(rec_count(&R, 0x90), 3);        /* each change auditions the tonic */
    comp_func_combo(&C, BTN_T1, 0);
    CHECK_EQ(C.scale, SCALE_COUNT - 1);
    comp_func_combo(&C, BTN_T4, 0);
    CHECK_EQ(C.scale, 0);
    CHECK(!comp_func_combo(&C, BTN_T2, 0));  /* brightness belongs to main.c */
    comp_tick(&C, 10000);
    CHECK_EQ(rec_hanging(&R), 0);            /* auditions released */
}

static void test_gen_mode_run_stop(void)
{
    setup();
    comp_set_mode(&C, MODE_GEN, 0);
    comp_fader(&C, 0, 127, 0);               /* density full */
    comp_button(&C, BTN_PLAY, true, 0);
    CHECK(C.gen.running);
    for (uint32_t t = 0; t < 3000; t += 5) comp_tick(&C, t);
    CHECK(rec_count(&R, 0x90) > 5);
    CHECK(rec_max_poly(&R) <= COMP_VOICE_CAP);
    comp_button(&C, BTN_PLAY, true, 3000);
    CHECK(!C.gen.running);
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_ext_start_ignored_outside_gen(void)
{
    setup();
    comp_ext_rt(&C, 0xFA, 0);
    for (int i = 0; i < 48; i++) comp_ext_rt(&C, 0xF8, (uint32_t)i * 20);
    CHECK_EQ(rec_count(&R, 0x90), 0);
    CHECK(!C.gen.running);
}

static void test_panic(void)
{
    setup();
    comp_set_mode(&C, MODE_STRUM, 0);
    comp_fader(&C, 0, 0, 0);
    comp_button(&C, BTN_PLAY, true, 0);      /* latch */
    comp_button(&C, BTN_T1, true, 1);
    comp_button(&C, BTN_T1, false, 2);
    comp_fader(&C, 0, 127, 3);
    CHECK(voices_count(&C.voices) > 0);
    comp_func_combo(&C, BTN_T3, 4);
    CHECK_EQ(voices_count(&C.voices), 0);
    CHECK(rec_has_cc(&R, 123, 0));
    CHECK_EQ(rec_hanging(&R), 0);
}

static void test_leds(void)
{
    uint8_t c[4]; bool t[4];
    setup();
    comp_leds(&C, 0, false, c, t);
    CHECK_EQ(c[0], 2); CHECK_EQ(c[1], 0);
    CHECK(t[1]);                              /* default range 2 octaves */
    comp_set_mode(&C, MODE_GEN, 0);
    comp_leds(&C, 0, false, c, t);
    CHECK_EQ(c[2], 2);
    C.root_pc = 5;                            /* F = 0101 */
    comp_leds(&C, 0, true, c, t);
    CHECK_EQ(c[0], 0); CHECK_EQ(c[1], 2); CHECK_EQ(c[2], 0); CHECK_EQ(c[3], 2);
}

int main(void)
{
    RUN(test_glide_faders);
    RUN(test_mode_change_all_off);
    RUN(test_strum_via_buttons);
    RUN(test_root_and_scale_combos);
    RUN(test_gen_mode_run_stop);
    RUN(test_ext_start_ignored_outside_gen);
    RUN(test_panic);
    RUN(test_leds);
    TEST_MAIN_END();
}
