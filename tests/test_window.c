#include "check.h"
#include "neodial/fonts.h"
#include "neodial/window.h"

void stub_wipe_scene(void);

static void loaded_fonts_come_from_the_window(void)
{
    const NeoDialWindow *window = window_load();
    window_follow(window);
    CHECK(window_ready());
    CHECK(window_font_medium_24() == window->medium_24);
}

static void a_wiped_window_falls_back_to_the_title_font(void)
{
    window_follow(window_load());
    stub_wipe_scene();
    CHECK(!window_ready());
    CHECK(window_font_medium_24() == &FONT_NEODIAL_MEDIUM_15);
}

static void following_again_after_a_wipe_brings_the_fonts_back(void)
{
    window_follow(window_load());
    stub_wipe_scene();
    CHECK(!window_ready());
    window_follow(window_load());
    CHECK(window_ready());
    CHECK(window_font_medium_24() != &FONT_NEODIAL_MEDIUM_15);
}

static void a_window_that_is_not_loaded_is_not_ready(void)
{
    window_follow(NULL);
    CHECK(!window_ready());
    CHECK(window_font_medium_24() == &FONT_NEODIAL_MEDIUM_15);
}

int main(void)
{
    CHECK_RUN(loaded_fonts_come_from_the_window, a_wiped_window_falls_back_to_the_title_font,
              following_again_after_a_wipe_brings_the_fonts_back,
              a_window_that_is_not_loaded_is_not_ready);
}
