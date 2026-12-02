#include "anim.h"
#include "test_util.h"

static uint8_t c[4];
static bool    t[4];

static int lit_track(void) { int n = 0; for (int i = 0; i < 4; i++) n += t[i]; return n; }

static void test_boot_climbs_from_the_bottom(void)
{
    CHECK(anim_boot(0, c, t));
    CHECK_EQ(c[3], 2); CHECK_EQ(c[0], 0);             /* tip at the bottom */
    CHECK(anim_boot(150, c, t));
    CHECK_EQ(c[2], 2); CHECK_EQ(c[3], 1);             /* stem left in ghost */
    CHECK(anim_boot(450, c, t));
    CHECK_EQ(c[0], 2);                                /* reached the top */
    CHECK_EQ(lit_track(), 0);
}

static void test_boot_unfurls_from_the_middle(void)
{
    anim_boot(600, c, t);
    CHECK(t[1] && t[2] && !t[0] && !t[3]);
    anim_boot(800, c, t);
    CHECK_EQ(lit_track(), 4);
    for (int i = 0; i < 4; i++) CHECK_EQ(c[i], 2);
    anim_boot(1050, c, t);
    for (int i = 0; i < 4; i++) CHECK_EQ(c[i], 1);    /* fading out */
}

static void test_boot_ends_dark(void)
{
    CHECK(!anim_boot(ANIM_BOOT_MS, c, t));
    CHECK_EQ(lit_track(), 0);
    for (int i = 0; i < 4; i++) CHECK_EQ(c[i], 0);
}

static void test_off_folds_in_then_drains_down(void)
{
    anim_off(0, c, t);
    CHECK_EQ(lit_track(), 4);
    anim_off(150, c, t);
    CHECK(t[1] && t[2] && !t[0] && !t[3]);
    anim_off(300, c, t);
    CHECK_EQ(lit_track(), 0);
    CHECK_EQ(c[0], 0); CHECK_EQ(c[3], 2);             /* top gone, bottom holds */
    anim_off(650, c, t);
    CHECK_EQ(c[2], 0); CHECK_EQ(c[3], 1);             /* bottom lingers in ghost */
    CHECK(!anim_off(ANIM_OFF_MS, c, t));
    CHECK_EQ(c[3], 0);
}

static void test_off_never_brightens(void)
{
    int prev = 99;
    for (uint32_t ms = 0; ms <= ANIM_OFF_MS; ms += 5) {
        anim_off(ms, c, t);
        int sum = lit_track() * 2;
        for (int i = 0; i < 4; i++) sum += c[i];
        CHECK(sum <= prev);
        prev = sum;
    }
}

static void test_countdown(void)
{
    anim_countdown(0, 1500, c, t);
    CHECK_EQ(lit_track(), 4);
    anim_countdown(400, 1500, c, t);
    CHECK_EQ(lit_track(), 3);
    CHECK(!t[3]);                                     /* right to left */
    anim_countdown(1499, 1500, c, t);
    CHECK_EQ(lit_track(), 1);
    anim_countdown(5000, 1500, c, t);
    CHECK_EQ(lit_track(), 0);
    CHECK(c[0] > 0);                                  /* column still pulsing */
}

int main(void)
{
    RUN(test_boot_climbs_from_the_bottom);
    RUN(test_boot_unfurls_from_the_middle);
    RUN(test_boot_ends_dark);
    RUN(test_off_folds_in_then_drains_down);
    RUN(test_off_never_brightens);
    RUN(test_countdown);
    TEST_MAIN_END();
}
