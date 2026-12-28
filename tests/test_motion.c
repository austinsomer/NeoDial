#include "check.h"
#include "neodial/motion.h"

static void a_16_ms_frame_moves_about_a_fifth_of_the_way(void)
{
    uint32_t fraction = motion_ease_fraction(16, false);
    CHECK(fraction > 14000 && fraction < 15500);
}

static void a_long_pause_moves_most_of_the_way(void)
{
    uint32_t fraction = motion_ease_fraction(100, false);
    CHECK(fraction > 50000 && fraction < 65536);
}

static void reduced_motion_jumps_straight_there(void)
{
    CHECK_EQUAL(MOTION_FRACTION_ONE, motion_ease_fraction(1, true));
    CHECK_EQUAL(2000, motion_approach(0, 2000, motion_ease_fraction(1, true)));
}

static void a_glide_goes_as_far_as_two_eases(void)
{
    CHECK_EQUAL(0, motion_glide_fraction(0));
    CHECK_EQUAL(MOTION_FRACTION_ONE * 3 / 4, motion_glide_fraction(MOTION_FRACTION_ONE / 2));
    CHECK_EQUAL(MOTION_FRACTION_ONE, motion_glide_fraction(MOTION_FRACTION_ONE));
}

static void a_position_snaps_when_close(void)
{
    CHECK_EQUAL(1000, motion_approach(999, 1000, 100));
    CHECK_EQUAL(-1000, motion_approach(-998, -1000, 100));
}

static void approaching_never_overshoots(void)
{
    int32_t position = 0;
    for (int frame = 0; frame < 200; frame++) {
        position = motion_approach(position, 3000, motion_ease_fraction(16, false));
        CHECK(position <= 3000);
    }
    CHECK_EQUAL(3000, position);
}

static void a_slide_starts_a_screen_away_and_ends_at_zero(void)
{
    Slide slide;
    slide_start(&slide, 1, 1000, false);
    CHECK_EQUAL(240, slide_offset(&slide, 240, 1000));
    int middle = slide_offset(&slide, 240, 1120);
    CHECK(middle > 0 && middle < 60);
    CHECK_EQUAL(0, slide_offset(&slide, 240, 1240));
    CHECK(!slide.active);
}

static void a_rise_lasts_longer_than_a_slide(void)
{
    Slide slide;
    slide_start(&slide, 1, 1000, false);
    slide_rise(&slide);
    CHECK_EQUAL(MOTION_ONE, slide_offset(&slide, MOTION_ONE, 1000));
    CHECK(slide_offset(&slide, MOTION_ONE, 1000 + MOTION_SLIDE_MS) > 0);
    CHECK_EQUAL(0, slide_offset(&slide, MOTION_ONE, 1000 + MOTION_RISE_MS));
    slide_start(&slide, 1, 1000, true);
    slide_rise(&slide);
    CHECK(!slide.active && !slide.rising);
}

static void reduced_motion_has_no_slide(void)
{
    Slide slide;
    slide_start(&slide, 1, 1000, true);
    CHECK_EQUAL(0, slide_offset(&slide, 240, 1000));
}

int main(void)
{
    CHECK_RUN(a_16_ms_frame_moves_about_a_fifth_of_the_way, a_long_pause_moves_most_of_the_way,
              reduced_motion_jumps_straight_there, a_glide_goes_as_far_as_two_eases,
              a_position_snaps_when_close, approaching_never_overshoots,
              a_slide_starts_a_screen_away_and_ends_at_zero, a_rise_lasts_longer_than_a_slide,
              reduced_motion_has_no_slide);
}
