#include <string.h>

#include "check.h"
#include "neodial/home_dial.h"
#include "neodial/motion.h"
#include "neodial/window.h"

enum {
    WIDTH = 240,
    HEIGHT = 320,
    STRIP = 32,
    UNTOUCHED = 0x1234
};

static Color whole[WIDTH * HEIGHT];
static Color other[WIDTH * HEIGHT];

static Home home_at(int32_t position)
{
    Home home;
    home_init(&home, home_sources(true, true, true, true), HOME_LIBRARY, 0);
    home.position = position;
    return home;
}

static void fill(Color *pixels)
{
    for (int index = 0; index < WIDTH * HEIGHT; index++) {
        pixels[index] = UNTOUCHED;
    }
}

static void the_dial_draws_the_same_in_strips(void)
{
    window_follow(window_load());
    for (int kind = 0; kind < PALETTE_COUNT; kind++) {
        const Palette *palette = palette_of((PaletteKind)kind);
        Home home = home_at(kind * 370);
        fill(whole);
        fill(other);
        Canvas canvas = canvas_make(whole, (Rect){0, 0, WIDTH, HEIGHT});
        home_dial_draw(&canvas, &home, palette);
        for (int top = 0; top < HEIGHT; top += STRIP) {
            Canvas strip = canvas_make(other + top * WIDTH, (Rect){0, top, WIDTH, STRIP});
            home_dial_draw(&strip, &home, palette);
        }
        CHECK(memcmp(whole, other, sizeof whole) == 0);
    }
}

static void a_sliding_dial_moves_whole(void)
{
    window_follow(window_load());
    Home home = home_at(2 * MOTION_ONE);
    for (int dx = -WIDTH; dx <= WIDTH; dx += 60) {
        fill(whole);
        fill(other);
        Canvas still = canvas_make(whole, (Rect){0, 0, WIDTH, HEIGHT});
        home_dial_draw(&still, &home, palette_of(PALETTE_HIFI));
        Canvas canvas = canvas_make(other, (Rect){0, 0, WIDTH, HEIGHT});
        Canvas moved = canvas_shifted(&canvas, dx, (Rect){0, 0, WIDTH, HEIGHT});
        home_dial_draw(&moved, &home, palette_of(PALETTE_HIFI));
        bool same = true;
        for (int y = 0; y < HEIGHT; y++) {
            for (int x = 0; x < WIDTH; x++) {
                int from = x - dx;
                Color wanted = from >= 0 && from < WIDTH ? whole[y * WIDTH + from] : UNTOUCHED;
                same = same && other[y * WIDTH + x] == wanted;
            }
        }
        CHECK(same);
    }
}

static void the_dial_stays_below_the_readout(void)
{
    window_follow(window_load());
    Home home = home_at(0);
    fill(whole);
    Canvas canvas = canvas_make(whole, (Rect){0, 0, WIDTH, HEIGHT});
    home_dial_draw(&canvas, &home, palette_of(PALETTE_HIFI));
    int touched = 0;
    for (int index = 0; index < WIDTH * 192; index++) {
        touched += whole[index] != UNTOUCHED;
    }
    CHECK_EQUAL(0, touched);
}

int main(void)
{
    CHECK_RUN(the_dial_draws_the_same_in_strips, a_sliding_dial_moves_whole,
              the_dial_stays_below_the_readout);
}
