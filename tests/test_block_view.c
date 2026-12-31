#include <string.h>

#include "check.h"
#include "neodial/block_view.h"
#include "neodial/motion.h"
#include "neodial/window.h"

enum {
    WIDTH = 240,
    HEIGHT = 320,
    STRIP = 32,
    CELLS = 24 * 18,
    CELL_PIXELS = 7 * 7
};

typedef void (*Drawer)(Canvas *canvas, const Palette *palette, int step);

static Color whole[WIDTH * HEIGHT];
static Color other[WIDTH * HEIGHT];

static void draw_loading_step(Canvas *canvas, const Palette *palette, int step)
{
    block_loading_draw(canvas, palette, step);
}

static void draw_intro_step(Canvas *canvas, const Palette *palette, int step)
{
    block_intro_draw(canvas, palette, (uint32_t)step);
}

static void draw_name_step(Canvas *canvas, const Palette *palette, int step)
{
    (void)step;
    block_name_draw(canvas, palette, "Turning off");
}

static void draw_update_step(Canvas *canvas, const Palette *palette, int step)
{
    UpdateLook look = {"Installing update", "Don't turn the player off", step};
    block_update_draw(canvas, palette, &look);
}

static void draw_usb_step(Canvas *canvas, const Palette *palette, int step)
{
    UsbLook look = {"Copying", "Don't unplug", 64, step, true, (uint32_t)step, 12345};
    block_usb_draw(canvas, palette, &look);
}

static void draw_calm_step(Canvas *canvas, const Palette *palette, int step)
{
    UsbLook look = {"Connected", "Eject before unplugging", 64, 0, true, BLOCK_INTRO_MS, 0};
    look.connected = step > 0;
    block_usb_draw(canvas, palette, &look);
}

static void draw_safe_step(Canvas *canvas, const Palette *palette, int step)
{
    SafeLook look = {"Safe to unplug", "Both drives are ejected", 64, (uint32_t)step};
    block_safe_draw(canvas, palette, &look);
}

static void draw_whole(Drawer draw, const Palette *palette, int step)
{
    Canvas canvas = canvas_make(whole, (Rect){0, 0, WIDTH, HEIGHT});
    draw(&canvas, palette, step);
}

static void check_strips(Drawer draw)
{
    for (int kind = 0; kind < PALETTE_COUNT; kind++) {
        const Palette *palette = palette_of((PaletteKind)kind);
        int step = kind * 100;
        draw_whole(draw, palette, step);
        for (int top = 0; top < HEIGHT; top += STRIP) {
            Canvas strip = canvas_make(other + top * WIDTH, (Rect){0, top, WIDTH, STRIP});
            draw(&strip, palette, step);
        }
        CHECK(memcmp(whole, other, sizeof whole) == 0);
    }
}

static int count_of(Color color, int from, int until)
{
    int count = 0;
    for (int index = from * WIDTH; index < until * WIDTH; index++) {
        count += whole[index] == color;
    }
    return count;
}

static void every_screen_draws_the_same_in_strips(void)
{
    window_follow(NULL);
    check_strips(draw_loading_step);
    check_strips(draw_intro_step);
    check_strips(draw_name_step);
    check_strips(draw_update_step);
    check_strips(draw_usb_step);
    check_strips(draw_calm_step);
    check_strips(draw_safe_step);
}

static void the_bars_rise_while_loading(void)
{
    window_follow(NULL);
    const Palette *palette = palette_of(PALETTE_HIFI);
    int before = -1;
    for (int loaded = 0; loaded <= MOTION_ONE; loaded += MOTION_ONE / 4) {
        draw_whole(draw_loading_step, palette, loaded);
        int lit = count_of(palette->meter, 0, HEIGHT);
        CHECK(lit > before || loaded == 0);
        before = lit;
    }
}

static void the_intro_follows_the_loading_bars(void)
{
    window_follow(NULL);
    const Palette *palette = palette_of(PALETTE_HIFI);
    draw_whole(draw_loading_step, palette, MOTION_ONE);
    memcpy(other, whole, sizeof whole);
    draw_whole(draw_intro_step, palette, 0);
    CHECK(memcmp(whole, other, sizeof whole) == 0);
}

static void the_intro_ends_on_the_name(void)
{
    window_follow(NULL);
    const Palette *palette = palette_of(PALETTE_HIFI);
    draw_whole(draw_intro_step, palette, BLOCK_INTRO_MS);
    memcpy(other, whole, sizeof whole);
    Canvas canvas = canvas_make(whole, (Rect){0, 0, WIDTH, HEIGHT});
    block_name_draw(&canvas, palette, "");
    CHECK(memcmp(whole, other, sizeof whole) == 0);
    CHECK(count_of(palette->ink, 0, HEIGHT) > 0);
}

static int cells_lit(const Palette *palette, int permille)
{
    draw_whole(draw_update_step, palette, permille);
    return count_of(palette->meter, 0, HEIGHT) / CELL_PIXELS;
}

static void the_lit_cells_match_the_percentage(void)
{
    window_follow(NULL);
    const Palette *palette = palette_of(PALETTE_HIFI);
    CHECK(cells_lit(palette, UPDATE_NO_NUMBER) == 0);
    for (int permille = 0; permille <= MOTION_ONE; permille++) {
        CHECK(cells_lit(palette, permille) == permille * CELLS / MOTION_ONE);
    }
}

static void moving_data_raises_the_bars(void)
{
    window_follow(NULL);
    const Palette *palette = palette_of(PALETTE_HIFI);
    draw_whole(draw_calm_step, palette, 0);
    CHECK(count_of(palette->meter, 0, HEIGHT) == 0);
    draw_whole(draw_calm_step, palette, 1);
    int calm = count_of(palette->meter, 0, HEIGHT);
    CHECK(calm > 0);
    draw_whole(draw_usb_step, palette, MOTION_ONE);
    CHECK(count_of(palette->meter, 0, HEIGHT) > calm);
}

static void the_tick_is_whole_in_time(void)
{
    window_follow(NULL);
    const Palette *palette = palette_of(PALETTE_HIFI);
    draw_whole(draw_safe_step, palette, BLOCK_SAFE_MS);
    memcpy(other, whole, sizeof whole);
    CHECK(count_of(palette->meter, 0, HEIGHT) > 0);
    CHECK(count_of(palette->acc, 0, HEIGHT) == 0);
    draw_whole(draw_safe_step, palette, 10 * BLOCK_SAFE_MS);
    CHECK(memcmp(whole, other, sizeof whole) == 0);
}

int main(void)
{
    CHECK_RUN(every_screen_draws_the_same_in_strips, the_bars_rise_while_loading,
              the_intro_follows_the_loading_bars, the_intro_ends_on_the_name,
              the_lit_cells_match_the_percentage, moving_data_raises_the_bars,
              the_tick_is_whole_in_time);
}
