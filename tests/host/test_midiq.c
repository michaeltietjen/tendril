#include "midiq.h"
#include "test_util.h"

static midi_msg_t M(uint8_t s, uint8_t d1, uint8_t d2)
{
    midi_msg_t m = { s, d1, d2, 0 };
    return m;
}

static void test_notes_keep_order(void)
{
    midiq_t q; midiq_init(&q);
    midiq_push(&q, M(0x90, 60, 100));
    midiq_push(&q, M(0x90, 64, 100));
    midiq_push(&q, M(0x80, 60, 0));
    midiq_push(&q, M(0x90, 60, 100));
    CHECK_EQ(midiq_count(&q), 4);
    midi_msg_t o;
    midiq_pop(&q, &o); CHECK_EQ(o.d1, 60); CHECK_EQ(o.len, 3);
    midiq_pop(&q, &o); CHECK_EQ(o.d1, 64);
    midiq_pop(&q, &o); CHECK_EQ(o.status, 0x80);
    midiq_pop(&q, &o); CHECK_EQ(o.status, 0x90);
}

static void test_cc_coalesces_in_place(void)
{
    midiq_t q; midiq_init(&q);
    midiq_push(&q, M(0xB0, 74, 10));
    midiq_push(&q, M(0x90, 60, 100));
    midiq_push(&q, M(0xB0, 74, 90));
    CHECK_EQ(midiq_count(&q), 2);
    midi_msg_t o;
    midiq_pop(&q, &o); CHECK_EQ(o.d1, 74); CHECK_EQ(o.d2, 90);
}

static void test_full_queue_note_off_cancels_on(void)
{
    midiq_t q; midiq_init(&q);
    for (int i = 0; i < MIDIQ_MAX; i++) midiq_push(&q, M(0x90, (uint8_t)i, 100));
    CHECK(!midiq_push(&q, M(0x90, 100, 100)));
    CHECK(midiq_push(&q, M(0x80, 5, 0)));
    CHECK_EQ(midiq_count(&q), MIDIQ_MAX - 1);
    midi_msg_t o; int seen5 = 0;
    while (midiq_pop(&q, &o)) seen5 |= (o.d1 == 5);
    CHECK(!seen5);
}

static void test_lengths(void)
{
    CHECK_EQ(midi_msg_len(0xC0), 2);
    CHECK_EQ(midi_msg_len(0x90), 3);
    CHECK_EQ(midi_msg_len(0xF8), 1);
}

int main(void)
{
    RUN(test_notes_keep_order);
    RUN(test_cc_coalesces_in_place);
    RUN(test_full_queue_note_off_cancels_on);
    RUN(test_lengths);
    TEST_MAIN_END();
}
