#include "arp.h"
#include "rec.h"
#include "test_util.h"

static rec_t R;
static voices_t V;
static arp_t A;
static const uint8_t S[4] = { 48, 52, 55, 60 };

static void setup(uint8_t pattern)
{
    rec_clear(&R);
    voices_init(&V, 0, 8, rec_out, &R);
    arp_init(&A, 7);
    A.pattern = pattern;
    A.rate = 3;                           /* 1/16 at 120 = 125 ms */
}

static int notes(int *out, int max)
{
    int k = 0;
    for (int i = 0; i < R.n && k < max; i++)
        if ((R.m[i].s & 0xF0) == 0x90) out[k++] = R.m[i].d1;
    return k;
}

static void run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        arp_tick(&A, &V, S, 4, 120, t);
        voices_tick(&V, t);
    }
}

static void test_rate(void)
{
    setup(ARP_UP);
    CHECK_EQ(arp_step_ms(&A, 120), 125);
    arp_set_rate_pos(&A, 0);   CHECK_EQ(A.rate, 0);
    arp_set_rate_pos(&A, 127); CHECK_EQ(A.rate, ARP_RATES - 1);
}

static void test_up(void)
{
    setup(ARP_UP);
    arp_start(&A, 0);
    run(125 * 8);
    int n[16], k = notes(n, 16);
    CHECK_EQ(k, 8);
    static const int want[8] = { 48, 52, 55, 60, 48, 52, 55, 60 };
    for (int i = 0; i < 8; i++) CHECK_EQ(n[i], want[i]);
    CHECK_EQ(R.m[0].d2, ARP_ACCENT);
}

static void test_down(void)
{
    setup(ARP_DOWN);
    arp_start(&A, 0);
    run(125 * 5);
    int n[8]; notes(n, 8);
    CHECK_EQ(n[0], 60); CHECK_EQ(n[3], 48); CHECK_EQ(n[4], 60);
}

static void test_updown_no_repeated_ends(void)
{
    setup(ARP_UPDOWN);
    arp_start(&A, 0);
    run(125 * 8);
    int n[16], k = notes(n, 16);
    static const int want[8] = { 48, 52, 55, 60, 55, 52, 48, 52 };
    CHECK_EQ(k, 8);
    for (int i = 0; i < 8; i++) CHECK_EQ(n[i], want[i]);
}

static void test_random_in_chord_no_repeats(void)
{
    setup(ARP_RANDOM);
    arp_start(&A, 0);
    run(125 * 40);
    int n[64], k = notes(n, 64);
    for (int i = 0; i < k; i++) {
        CHECK(n[i] == 48 || n[i] == 52 || n[i] == 55 || n[i] == 60);
        if (i) CHECK(n[i] != n[i - 1]);
    }
}

static void test_off_and_stop(void)
{
    setup(ARP_OFF);
    arp_start(&A, 0);
    run(1000);
    CHECK_EQ(R.n, 0);
    setup(ARP_UP);
    arp_start(&A, 0);
    run(300);
    arp_stop(&A, &V);
    run(1000);                           /* stopped: no more notes */
    CHECK_EQ(voices_count(&V), 0);
    CHECK_EQ(rec_hanging(&R), 0);
    CHECK(rec_count(&R, 0x90) <= 3);
}

static void test_pattern_cycle(void)
{
    setup(ARP_OFF);
    for (int i = 0; i < ARP_PATTERNS; i++) arp_next_pattern(&A);
    CHECK_EQ(A.pattern, ARP_OFF);
}

int main(void)
{
    RUN(test_rate);
    RUN(test_up);
    RUN(test_down);
    RUN(test_updown_no_repeated_ends);
    RUN(test_random_in_chord_no_repeats);
    RUN(test_off_and_stop);
    RUN(test_pattern_cycle);
    TEST_MAIN_END();
}
