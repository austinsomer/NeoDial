#include <string.h>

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

static void the_lock_screen_draws_the_same_in_strips(void)
{
    static Color whole[240 * 320];
    static Color strips[240 * 320];
    static const char *const CLOCKS[] = {"14:41", "9:05 PM", "--:--"};
    Meter meter = {.lit = true};
    meter.level[3] = 100;
    meter.peak[3] = 180;
    window_follow(window_load());
    for (int index = 0; index < 24; index++) {
        LockLook look = {.heading = "LOCKED",
                         .palette = palette_of(index % 6 < 3 ? PALETTE_HIFI : PALETTE_PAPER),
                         .meter = &meter,
                         .clock = CLOCKS[index % 3],
                         .title = "Title",
                         .detail = "Artist",
                         .battery_percent = 50,
                         .unlock = index / 6 * 1000 / 3,
                         .spectrum = index % 2 == 0};
        Canvas canvas = canvas_make(whole, (Rect){0, 0, 240, 320});
        lock_view_draw(&canvas, &look);
        for (int top = 0; top < 320; top += 32) {
            Canvas strip = canvas_make(strips + top * 240, (Rect){0, top, 240, 32});
            lock_view_draw(&strip, &look);
        }
        CHECK(memcmp(whole, strips, sizeof whole) == 0);
    }
}

static int touched_above_clock(PaletteKind kind, const char *clock)
{
    static Color pixels[240 * 320];
    enum {
        ABOVE = 26
    };
    LockLook look = {.heading = "LOCKED",
                     .palette = palette_of(kind),
                     .clock = clock,
                     .title = "",
                     .detail = ""};
    window_follow(window_load());
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    lock_view_draw(&canvas, &look);
    int touched = 0;
    for (int x = 0; x < 240; x++) {
        touched += pixels[ABOVE * 240 + x] != look.palette->bg;
    }
    return touched;
}

static void the_clock_glows_on_dark_themes_only(void)
{
    CHECK(touched_above_clock(PALETTE_HIFI, "20:56") > 40);
    CHECK(touched_above_clock(PALETTE_INK, "20:56") > 40);
    CHECK_EQUAL(0, touched_above_clock(PALETTE_PAPER, "20:56"));
    CHECK_EQUAL(0, touched_above_clock(PALETTE_HIFI, ""));
    CHECK_EQUAL(0, touched_above_clock(PALETTE_HIFI, "88:88:88:88"));
}

static void a_missing_window_leaves_the_lock_screen_blank(void)
{
    static Color pixels[240 * 320];
    LockLook look = {.heading = "LOCKED", .palette = palette_of(PALETTE_HIFI)};
    window_follow(NULL);
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    lock_view_draw(&canvas, &look);
    CHECK_EQUAL(look.palette->bg, pixels[240 * 100]);
}

int main(void)
{
    CHECK_RUN(loaded_fonts_come_from_the_window, a_wiped_window_falls_back_to_the_title_font,
              following_again_after_a_wipe_brings_the_fonts_back,
              a_window_that_is_not_loaded_is_not_ready, the_lock_screen_draws_the_same_in_strips,
              the_clock_glows_on_dark_themes_only, a_missing_window_leaves_the_lock_screen_blank);
}
