#include <stdio.h>

#include "gfx/color.h"
#include "neodial/draw.h"

static int failures;

static void check_color(const char *name, Color actual, Color expected)
{
    if (actual != expected) {
        printf("FAIL %s: expected 0x%04X, got 0x%04X\n", name, (unsigned)expected,
               (unsigned)actual);
        failures++;
    }
}

enum {
    WIDE = 240,
    TALL = 320,
    STRIP = 32,
    DOT_STEP = 20
};

static Color expected_pixels[WIDE * TALL];
static Color strip_pixels[WIDE * STRIP];

static void dot(int x, int y)
{
    if (x >= 0 && x < WIDE && y >= 0 && y < TALL) {
        expected_pixels[y * WIDE + x] = 0xFFFF;
    }
}

static void clear_expected(void)
{
    for (int index = 0; index < WIDE * TALL; index++) {
        expected_pixels[index] = 0;
    }
}

static void compare_strips(const char *name, void (*draw)(Canvas *canvas, int which), int which)
{
    for (int top = 0; top < TALL; top += STRIP) {
        Canvas canvas = canvas_make(strip_pixels, (Rect){0, top, WIDE, STRIP});
        canvas_clear(&canvas, 0);
        draw(&canvas, which);
        for (int index = 0; index < WIDE * STRIP; index++) {
            if (strip_pixels[index] != expected_pixels[top * WIDE + index]) {
                printf("FAIL %s %d differs at %d,%d\n", name, which, index % WIDE,
                       top + index / WIDE);
                failures++;
                return;
            }
        }
    }
}

static const DrawPolar ARCS[] = {{120, 430, 206}, {120, 130, 38}, {60, 60, 5}, {120, 160, 150}};
static const Point ARC_ENDS[] = {{-5400, 5400}, {0, 36000}, {4500, 33000}, {-9000, 20000}};

static void draw_one_arc(Canvas *canvas, int which)
{
    draw_arc(canvas, ARCS[which], ARC_ENDS[which].x, ARC_ENDS[which].y, 0xFFFF);
}

static void draw_one_disc(Canvas *canvas, int halves)
{
    draw_disc(canvas, (Point){100, 97}, halves, 0xFFFF);
}

static void draw_one_ring(Canvas *canvas, int which)
{
    draw_ring(canvas, ARCS[which], DRAW_FINE, 0xFFFF);
}

static void draw_one_tick(Canvas *canvas, int angle)
{
    draw_tick(canvas, ARCS[0], (DrawTick){angle, 10, DRAW_FINE}, 0xFFFF);
}

static void smooth_shapes_join_up_between_strips(void)
{
    Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    for (int which = 0; which < 4; which++) {
        canvas_clear(&whole, 0);
        draw_one_ring(&whole, which);
        compare_strips("ring", draw_one_ring, which);
    }
    for (int angle = -3000; angle <= 3000; angle += 75) {
        canvas_clear(&whole, 0);
        draw_one_tick(&whole, angle);
        compare_strips("tick", draw_one_tick, angle);
    }
}

static void a_ring_is_equally_heavy_all_along(void)
{
    static const Color GREEN = 0x3F;
    Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    canvas_clear(&whole, 0);
    draw_one_ring(&whole, 0);
    for (int x = 0; x < WIDE; x++) {
        int weight = 0;
        for (int y = 0; y < TALL; y++) {
            weight += (canvas_pixel_at(&whole, x, y) >> 5) & GREEN;
        }
        int slant = 63 * 206 / (206 - (x - 120) * (x - 120) / 412);
        if (weight * 100 < slant * 105 || weight * 100 > slant * 150) {
            printf("FAIL ring weighs %d of %d at %d\n", weight, slant, x);
            failures++;
        }
        if (canvas_pixel_at(&whole, x, 100) != 0) {
            printf("FAIL ring strays at %d\n", x);
            failures++;
        }
    }
}

static const Point LINE_ENDS[] = {{10, 5}, {200, 300}, {200, 30}, {30, 200}, {9, 9}, {120, 9}};

static void draw_one_line(Canvas *canvas, int which)
{
    draw_line(canvas, LINE_ENDS[which], LINE_ENDS[which + 1], 0xFFFF);
}

static void shapes_match_dot_by_dot_drawing_in_every_strip(void)
{
    for (int which = 0; which < 4; which++) {
        clear_expected();
        for (int angle = ARC_ENDS[which].x; angle <= ARC_ENDS[which].y; angle += DOT_STEP) {
            Point point = draw_polar_point(ARCS[which], angle);
            dot(point.x, point.y);
        }
        compare_strips("arc", draw_one_arc, which);
    }
    for (int halves = 0; halves <= 120; halves++) {
        clear_expected();
        for (int dy = -61; dy <= 61; dy++) {
            for (int dx = -61; dx <= 61; dx++) {
                if (4 * (dx * dx + dy * dy) <= halves * halves) {
                    dot(100 + dx, 97 + dy);
                }
            }
        }
        compare_strips("disc", draw_one_disc, halves);
    }
    for (int which = 0; which < 5; which++) {
        Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
        canvas_clear(&whole, 0);
        draw_one_line(&whole, which);
        compare_strips("line", draw_one_line, which);
    }
}

int main(void)
{
    shapes_match_dot_by_dot_drawing_in_every_strip();
    smooth_shapes_join_up_between_strips();
    a_ring_is_equally_heavy_all_along();
    check_color("none keeps the background", draw_fade(0x0000, 0xFFFF, 0), 0x0000);
    check_color("opaque takes the colour", draw_fade(0x0000, 0xFFFF, DRAW_OPAQUE), 0xFFFF);
    check_color("half mixes", draw_fade(0x0000, 0xFFFF, 128), color_blend(0x0000, 0xFFFF, 8));
    check_color("a quarter is still a mix", draw_fade(0x0000, 0xFFFF, 64),
                color_blend(0x0000, 0xFFFF, 4));
    if (draw_alpha(DRAW_OPAQUE) != COLOR_ALPHA_OPAQUE || draw_alpha(0) != 0) {
        printf("FAIL draw_alpha ends\n");
        failures++;
    }
    static Color pixels[16 * 16];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 16, 16});
    draw_pointer_right(&canvas, (Point){7, 8}, 7, 0xFFFF);
    check_color("the right pointer's tip is a single pixel", canvas_pixel_at(&canvas, 7, 7),
                0x0000);
    check_color("the right pointer's tip is where it was asked", canvas_pixel_at(&canvas, 7, 8),
                0xFFFF);
    check_color("the right pointer's base is at the left", canvas_pixel_at(&canvas, 0, 1), 0xFFFF);
    if (failures != 0) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("ok\n");
    return 0;
}
