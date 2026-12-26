#include "check.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/glide.h"

enum {
    TRAVEL = 40,
    OUT_MS = TRAVEL * GLIDE_PIXEL_MS,
    ROUND_MS = GLIDE_WAIT_MS + OUT_MS + GLIDE_HOLD_MS + OUT_MS / GLIDE_BACK_SPEED
};

static void a_title_that_fits_never_moves(void)
{
    for (uint32_t elapsed = 0; elapsed < 20000; elapsed += 50) {
        CHECK_EQUAL(0, glide_offset(0, elapsed));
        CHECK_EQUAL(0, glide_offset(-12, elapsed));
    }
}

static void a_long_title_waits_then_moves_to_its_end_and_back(void)
{
    CHECK_EQUAL(0, glide_offset(TRAVEL, GLIDE_WAIT_MS));
    CHECK_EQUAL(TRAVEL / 2, glide_offset(TRAVEL, GLIDE_WAIT_MS + OUT_MS / 2));
    CHECK_EQUAL(TRAVEL, glide_offset(TRAVEL, GLIDE_WAIT_MS + OUT_MS));
    CHECK_EQUAL(TRAVEL, glide_offset(TRAVEL, GLIDE_WAIT_MS + OUT_MS + GLIDE_HOLD_MS - 1));
    CHECK_EQUAL(0, glide_offset(TRAVEL, ROUND_MS));
}

static void it_moves_one_pixel_at_a_time_on_the_way_out(void)
{
    int before = 0;
    for (uint32_t elapsed = 0; elapsed < GLIDE_WAIT_MS + OUT_MS + GLIDE_HOLD_MS; elapsed++) {
        int offset = glide_offset(TRAVEL, elapsed);
        CHECK(offset - before >= 0 && offset - before <= 1);
        before = offset;
    }
}

static void it_rests_after_two_rounds(void)
{
    CHECK_EQUAL(TRAVEL, glide_offset(TRAVEL, ROUND_MS + GLIDE_WAIT_MS + OUT_MS));
    for (uint32_t elapsed = GLIDE_ROUNDS * ROUND_MS; elapsed < 60000; elapsed += 50) {
        CHECK_EQUAL(0, glide_offset(TRAVEL, elapsed));
    }
}

static void a_new_title_starts_again(void)
{
    Glide glide = {0};
    glide_follow(&glide, 1, TRAVEL, 100);
    glide_follow(&glide, 1, TRAVEL, 100 + GLIDE_WAIT_MS + OUT_MS);
    CHECK_EQUAL(TRAVEL, glide.shown);
    glide_follow(&glide, 2, TRAVEL, 100 + GLIDE_WAIT_MS + OUT_MS + 10);
    CHECK_EQUAL(0, glide.shown);
}

static void a_frame_is_due_only_when_the_title_has_moved(void)
{
    Glide glide = {0};
    glide_follow(&glide, 1, TRAVEL, 0);
    CHECK(!glide_due(&glide, GLIDE_WAIT_MS));
    CHECK(glide_due(&glide, GLIDE_WAIT_MS + GLIDE_PIXEL_MS));
    glide_follow(&glide, 1, TRAVEL, GLIDE_WAIT_MS + GLIDE_PIXEL_MS);
    CHECK(!glide_due(&glide, GLIDE_WAIT_MS + GLIDE_PIXEL_MS + 1));
    CHECK(!glide_due(&(Glide){.travel = 0}, 5000));
}

static void only_the_part_that_does_not_fit_is_hidden(void)
{
    DrawText style = {.font = &FONT_NEODIAL_MEDIUM_15, .max_width = 60};
    CHECK_EQUAL(0, draw_text_hidden(style, "Hi"));
    CHECK(draw_text_hidden(style, "A title much too long to fit") > 60);
    style.max_width = 0;
    CHECK_EQUAL(0, draw_text_hidden(style, "A title much too long to fit"));
}

int main(void)
{
    CHECK_RUN(a_title_that_fits_never_moves, a_long_title_waits_then_moves_to_its_end_and_back,
              it_moves_one_pixel_at_a_time_on_the_way_out, it_rests_after_two_rounds,
              a_new_title_starts_again, a_frame_is_due_only_when_the_title_has_moved,
              only_the_part_that_does_not_fit_is_hidden);
}
