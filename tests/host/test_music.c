#include "music.h"
#include "test_util.h"

static void test_degrees_major(void)
{
    CHECK_EQ(music_degree_note(60, SCALE_MAJOR, 0), 60);
    CHECK_EQ(music_degree_note(60, SCALE_MAJOR, 2), 64);
    CHECK_EQ(music_degree_note(60, SCALE_MAJOR, 7), 72);
    CHECK_EQ(music_degree_note(60, SCALE_MAJOR, -1), 59);   /* B below */
    CHECK_EQ(music_degree_note(60, SCALE_MAJOR, -7), 48);
    CHECK_EQ(music_degree_note(60, SCALE_MAJOR, -8), 47);
}

static void test_pentatonic(void)
{
    CHECK_EQ(music_scale_len(SCALE_MIN_PENT), 5);
    CHECK_EQ(music_degree_note(57, SCALE_MIN_PENT, 5), 69);
    CHECK_EQ(music_degree_note(57, SCALE_MIN_PENT, 1), 60);
}

static void test_clamped(void)
{
    CHECK_EQ(music_degree_note(120, SCALE_MAJOR, 30), 127);
    CHECK_EQ(music_degree_note(5, SCALE_MAJOR, -30), 0);
}

static void test_diatonic_chords(void)
{
    uint8_t n[4];
    CHECK_EQ(music_chord(60, SCALE_MAJOR, 0, QUAL_TRIAD, n), 3);
    CHECK_EQ(n[0], 60); CHECK_EQ(n[1], 64); CHECK_EQ(n[2], 67);
    music_chord(60, SCALE_MAJOR, 1, QUAL_TRIAD, n);              /* ii = Dm */
    CHECK_EQ(n[0], 62); CHECK_EQ(n[1], 65); CHECK_EQ(n[2], 69);
    music_chord(60, SCALE_MAJOR, 6, QUAL_TRIAD, n);              /* vii dim */
    CHECK_EQ(n[0], 71); CHECK_EQ(n[1], 74); CHECK_EQ(n[2], 77);
    CHECK_EQ(music_chord(60, SCALE_MAJOR, 4, QUAL_SEVENTH, n), 4); /* G7 */
    CHECK_EQ(n[0], 67); CHECK_EQ(n[1], 71); CHECK_EQ(n[2], 74); CHECK_EQ(n[3], 77);
    music_chord(60, SCALE_MAJOR, 0, QUAL_SUS4, n);
    CHECK_EQ(n[1], 65);
    music_chord(60, SCALE_MAJOR, 0, QUAL_ADD9, n);
    CHECK_EQ(n[3], 74);
}

static void test_pentatonic_chords_use_parent(void)
{
    uint8_t n[4];
    /* A minor pentatonic -> A natural minor: i = Am */
    music_chord(57, SCALE_MIN_PENT, 0, QUAL_TRIAD, n);
    CHECK_EQ(n[0], 57); CHECK_EQ(n[1], 60); CHECK_EQ(n[2], 64);
}

static void test_zone_endpoints(void)
{
    CHECK_EQ(music_zone(-1, 0, 10, 40), 0);
    CHECK_EQ(music_zone(-1, 127, 10, 40), 9);
    CHECK_EQ(music_zone(-1, 64, 1, 40), 0);
}

static void test_zone_hysteresis(void)
{
    /* boundary between zone 3 and 4 of 10 sits at pos 51.2 */
    int z = music_zone(-1, 51, 10, 40);
    CHECK_EQ(z, 3);
    CHECK_EQ(music_zone(z, 52, 10, 40), 3);     /* just over: held */
    CHECK_EQ(music_zone(z, 54, 10, 40), 3);
    z = music_zone(z, 58, 10, 40);              /* well over: moves */
    CHECK_EQ(z, 4);
    CHECK_EQ(music_zone(z, 51, 10, 40), 4);     /* back to the edge: held */
    CHECK_EQ(music_zone(z, 45, 10, 40), 3);
}

static void test_open_chord(void)
{
    uint8_t n[MUSIC_MAX_CHORD];
    CHECK_EQ(music_chord(60, SCALE_MAJOR, 0, QUAL_OPEN, n), 4);
    CHECK_EQ(n[0], 60); CHECK_EQ(n[1], 67); CHECK_EQ(n[2], 72); CHECK_EQ(n[3], 76);
    music_chord(60, SCALE_MAJOR, 5, QUAL_OPEN, n);              /* Am open: A E A C */
    CHECK_EQ(n[0], 69); CHECK_EQ(n[1], 76); CHECK_EQ(n[2], 81); CHECK_EQ(n[3], 84);
}

int main(void)
{
    RUN(test_open_chord);
    RUN(test_degrees_major);
    RUN(test_pentatonic);
    RUN(test_clamped);
    RUN(test_diatonic_chords);
    RUN(test_pentatonic_chords_use_parent);
    RUN(test_zone_endpoints);
    RUN(test_zone_hysteresis);
    TEST_MAIN_END();
}
