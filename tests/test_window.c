#include <string.h>

#include "check.h"
#include "neodial/chrome.h"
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
    for (int index = 0; index < 48; index++) {
        (void)chrome_set_status(true, index >= 36, CHROME_STOPPED);
        LockLook look = {.heading = "LOCKED",
                         .palette = palette_of(index % 6 < 3 ? PALETTE_HIFI : PALETTE_PAPER),
                         .meter = &meter,
                         .clock = CLOCKS[index % 3],
                         .title = "Title",
                         .detail = "Artist",
                         .battery_percent = 50,
                         .unlock = index % 24 / 6 * 1000 / 3,
                         .spectrum = index % 2 == 0,
                         .charge = index >= 24,
                         .charge_note = "Charging"};
        Canvas canvas = canvas_make(whole, (Rect){0, 0, 240, 320});
        lock_view_draw(&canvas, &look);
        for (int top = 0; top < 320; top += 32) {
            Canvas strip = canvas_make(strips + top * 240, (Rect){0, top, 240, 32});
            lock_view_draw(&strip, &look);
        }
        CHECK(memcmp(whole, strips, sizeof whole) == 0);
    }
}

static int lit_in_cell(int percent)
{
    static Color pixels[240 * 320];
    enum {
        ROW = 137
    };
    LockLook look = {.heading = "LOCKED",
                     .palette = palette_of(PALETTE_PAPER),
                     .clock = "14:41",
                     .title = "",
                     .detail = "",
                     .battery_percent = percent,
                     .charge = true,
                     .charge_note = "Charging"};
    (void)chrome_set_status(true, false, CHROME_STOPPED);
    window_follow(window_load());
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    lock_view_draw(&canvas, &look);
    int lit = 0;
    for (int x = 0; x < 240; x++) {
        lit += pixels[ROW * 240 + x] == look.palette->acc;
    }
    return lit;
}

static void the_charge_picture_fills_with_the_battery(void)
{
    CHECK_EQUAL(0, lit_in_cell(-1));
    CHECK_EQUAL(0, lit_in_cell(0));
    CHECK_EQUAL(7, lit_in_cell(1));
    CHECK_EQUAL(35, lit_in_cell(50));
    CHECK_EQUAL(70, lit_in_cell(100));
}

static void the_battery_in_the_corner_changes_with_the_cable(void)
{
    static Color loose[240 * 26];
    static Color plugged[240 * 26];
    const Palette *palette = palette_of(PALETTE_ONE_BIT);
    Canvas canvas = canvas_make(loose, (Rect){0, 0, 240, 26});
    canvas_clear(&canvas, palette->bg);
    CHECK(chrome_set_status(true, true, CHROME_STOPPED));
    CHECK(chrome_set_status(true, false, CHROME_STOPPED));
    chrome_status(&canvas, palette, "", 60);
    CHECK(chrome_set_status(true, true, CHROME_STOPPED));
    CHECK(!chrome_set_status(true, true, CHROME_STOPPED));
    canvas = canvas_make(plugged, (Rect){0, 0, 240, 26});
    canvas_clear(&canvas, palette->bg);
    chrome_status(&canvas, palette, "", 60);
    CHECK(memcmp(loose, plugged, sizeof loose) != 0);
}

static void a_low_battery_stands_out_until_it_is_plugged_in(void)
{
    static Color pixels[240 * 26];
    const Palette *palette = palette_of(PALETTE_PAPER);
    static const struct {
        int percent;
        bool plugged;
        bool marked;
    } CASES[] = {{-1, false, false},
                 {0, false, true},
                 {10, false, true},
                 {11, false, false},
                 {10, true, false}};
    for (size_t index = 0; index < sizeof CASES / sizeof CASES[0]; index++) {
        (void)chrome_set_status(true, CASES[index].plugged, CHROME_STOPPED);
        Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 26});
        canvas_clear(&canvas, palette->bg);
        chrome_status(&canvas, palette, "", CASES[index].percent);
        CHECK_EQUAL(CASES[index].marked ? palette->acc : palette->ink, pixels[9 * 240 + 206]);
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
              the_charge_picture_fills_with_the_battery,
              the_battery_in_the_corner_changes_with_the_cable,
              a_low_battery_stands_out_until_it_is_plugged_in, the_clock_glows_on_dark_themes_only,
              a_missing_window_leaves_the_lock_screen_blank);
}
