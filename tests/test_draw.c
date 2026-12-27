#include <stddef.h>
#include <stdio.h>

#include "gfx/color.h"
#include "neodial/cover.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/icons.h"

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
    COVER_SOURCE = 120,
    STRIP = 32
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

static void a_label_at_full_size_is_plain_text(void)
{
    static Color label_pixels[WIDE * STRIP];
    Canvas plain = canvas_make(strip_pixels, (Rect){0, 0, WIDE, STRIP});
    Canvas scaled = canvas_make(label_pixels, (Rect){0, 0, WIDE, STRIP});
    canvas_clear(&plain, 0);
    canvas_clear(&scaled, 0);
    DrawText style = {.font = &FONT_NEODIAL_MEDIUM_24, .color = 0xFFFF, .align = DRAW_CENTER};
    draw_text(&plain, style, (Point){120, 24}, "Playlists");
    draw_label(&scaled, (DrawLabel){style.font, style.color, DRAW_PIXEL},
               (DrawFine){120 * DRAW_PIXEL, 24 * DRAW_PIXEL}, "Playlists");
    int inked = 0;
    for (int index = 0; index < WIDE * STRIP; index++) {
        inked += strip_pixels[index] != 0;
        if (strip_pixels[index] != label_pixels[index]) {
            printf("FAIL label differs at %d,%d\n", index % WIDE, index / WIDE);
            failures++;
            return;
        }
    }
    if (inked == 0) {
        printf("FAIL label drew nothing\n");
        failures++;
    }
}

static void draw_one_label(Canvas *canvas, int scale)
{
    draw_label(canvas, (DrawLabel){&FONT_NEODIAL_MEDIUM_24, 0xFFFF, scale},
               (DrawFine){120 * DRAW_PIXEL + scale / 2, 104 * DRAW_PIXEL + scale / 3}, "Playing");
}

static void labels_join_up_between_strips(void)
{
    Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    for (int scale = 128; scale <= DRAW_PIXEL; scale += 9) {
        canvas_clear(&whole, 0);
        draw_one_label(&whole, scale);
        compare_strips("label", draw_one_label, scale);
    }
}

static void draw_one_icon(Canvas *canvas, int icon)
{
    icon_draw(canvas, (Icon)icon, (DrawFine){120 * DRAW_PIXEL + 70, 96 * DRAW_PIXEL + 90},
              17 * DRAW_PIXEL, 0xFFFF);
}

static int icon_ink(const Canvas *whole, int from_x, int to_x)
{
    int ink = 0;
    for (int y = 0; y < TALL; y++) {
        for (int x = from_x; x < to_x; x++) {
            ink += canvas_pixel_at(whole, x, y) != 0;
        }
    }
    return ink;
}

static void icons_stay_in_their_square_and_join_up(void)
{
    Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    for (int icon = 0; icon < ICON_COUNT; icon++) {
        canvas_clear(&whole, 0);
        draw_one_icon(&whole, icon);
        compare_strips("icon", draw_one_icon, icon);
        int inside = icon_ink(&whole, 109, 132);
        if (inside < 30 || icon_ink(&whole, 0, WIDE) != inside) {
            printf("FAIL icon %d: %d inside\n", icon, inside);
            failures++;
        }
    }
}

static const char LONG_TITLE[] = "A title that is much too long for its place";

static void draw_one_title(Canvas *canvas, int glide)
{
    DrawText style = {
        .font = &FONT_NEODIAL_MEDIUM_15, .color = 0xFFFF, .max_width = 120, .glide = glide};
    draw_text(canvas, style, (Point){40, 100}, LONG_TITLE);
}

static int brightest(const Canvas *whole, int x)
{
    int most = 0;
    for (int y = 0; y < TALL; y++) {
        int green = canvas_pixel_at(whole, x, y) >> 5 & 0x3F;
        most = green > most ? green : most;
    }
    return most;
}

static void long_titles_fade_where_they_go_on(void)
{
    Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    DrawText style = {.font = &FONT_NEODIAL_MEDIUM_15, .max_width = 120};
    int hidden = draw_text_hidden(style, LONG_TITLE);
    const int glides[] = {0, hidden / 2, hidden};
    for (int which = 0; which < 3; which++) {
        canvas_clear(&whole, 0);
        draw_one_title(&whole, glides[which]);
        compare_strips("title", draw_one_title, glides[which]);
        int left = brightest(&whole, 40) + brightest(&whole, 41);
        int right = brightest(&whole, 158) + brightest(&whole, 159);
        if ((which > 0 && left > 20) || (which < 2 && right > 20)) {
            printf("FAIL title at %d ends at %d and %d\n", glides[which], left, right);
            failures++;
        }
        if (icon_ink(&whole, 0, 40) != 0 || icon_ink(&whole, 160, WIDE) != 0) {
            printf("FAIL title at %d strays\n", glides[which]);
            failures++;
        }
    }
}

static const Point LINE_ENDS[] = {{10, 5}, {200, 300}, {200, 30}, {30, 200}, {9, 9}, {120, 9}};

static void draw_one_missing_cover(Canvas *canvas, int side)
{
    CoverArt art = {.present = false, .placeholder = COLOR_RGB(0x2F, 0x4A, 0x5C)};
    cover_draw(canvas, art, (Point){120, 150}, side);
}

static void a_missing_cover_is_a_record_inside_its_square(void)
{
    static const int SIDES[] = {1, 6, 13, 24, 46, 62, 140, 174};
    Color ground = COLOR_RGB(0x2F, 0x4A, 0x5C);
    for (size_t index = 0; index < sizeof SIDES / sizeof SIDES[0]; index++) {
        int side = SIDES[index];
        Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
        clear_expected();
        draw_one_missing_cover(&whole, side);
        compare_strips("missing cover", draw_one_missing_cover, side);
        int left = 120 - side / 2;
        int top = 150 - side / 2;
        if (side >= 13) {
            check_color("corner", canvas_pixel_at(&whole, left, top), ground);
            check_color("far corner", canvas_pixel_at(&whole, left + side - 1, top + side - 1),
                        ground);
        }
        check_color("left of the cover", canvas_pixel_at(&whole, left - 1, 150), 0);
        check_color("right of the cover", canvas_pixel_at(&whole, left + side, 150), 0);
        check_color("above the cover", canvas_pixel_at(&whole, 120, top - 1), 0);
        check_color("below the cover", canvas_pixel_at(&whole, 120, top + side), 0);
    }
}

static void draw_one_line(Canvas *canvas, int which)
{
    draw_line(canvas, LINE_ENDS[which], LINE_ENDS[which + 1], 0xFFFF);
}

static void shapes_match_dot_by_dot_drawing_in_every_strip(void)
{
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

static uint8_t cover_blocks[COVER_SOURCE * COVER_SOURCE / 2];

static BlockImage patterned_cover(void)
{
    uint32_t state = 1;
    for (uint32_t index = 0; index < sizeof cover_blocks; index++) {
        state = state * 1103515245u + 12345u;
        cover_blocks[index] = (uint8_t)(state >> 16);
    }
    return (BlockImage){cover_blocks, COVER_SOURCE};
}

static void draw_one_cover(Canvas *canvas, int side)
{
    CoverArt art = {.image = {cover_blocks, COVER_SOURCE}, .present = true};
    cover_draw(canvas, art, (Point){131, 147}, side);
}

static void draw_one_fade(Canvas *canvas, int clear_y)
{
    draw_one_cover(canvas, COVER_SOURCE);
    cover_fade(
        canvas,
        (CoverFade){.clear_y = clear_y, .solid_y = 200, .strength = DRAW_OPAQUE, .color = 0x1234});
}

static void covers_join_up_between_strips(void)
{
    static const int SIDES[] = {40, 60, 91, 120, 140, 200, 240, 262};
    Canvas whole = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    patterned_cover();
    for (uint32_t index = 0; index < sizeof SIDES / sizeof SIDES[0]; index++) {
        canvas_clear(&whole, 0);
        draw_one_cover(&whole, SIDES[index]);
        compare_strips("cover", draw_one_cover, SIDES[index]);
    }
    canvas_clear(&whole, 0);
    draw_one_fade(&whole, 150);
    compare_strips("fade", draw_one_fade, 150);
}

static void a_cover_at_its_own_size_is_copied(void)
{
    BlockImage image = patterned_cover();
    Color row[COVER_SOURCE];
    Canvas canvas = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    cover_draw(&canvas, (CoverArt){.image = image, .present = true},
               (Point){COVER_SOURCE / 2, COVER_SOURCE / 2}, COVER_SOURCE);
    for (int y = 0; y < COVER_SOURCE; y++) {
        block_image_row(image, y, 0, COVER_SOURCE, row);
        for (int x = 0; x < COVER_SOURCE; x++) {
            check_color("a copied cover", canvas_pixel_at(&canvas, x, y), row[x]);
        }
    }
}

static void a_fade_ends_in_the_background(void)
{
    Canvas canvas = canvas_make(expected_pixels, (Rect){0, 0, WIDE, TALL});
    canvas_fill_rect(&canvas, (Rect){0, 0, WIDE, TALL}, 0xFFFF);
    cover_fade(
        &canvas,
        (CoverFade){.clear_y = 100, .solid_y = 140, .strength = DRAW_OPAQUE, .color = 0x1234});
    for (int x = 0; x < WIDE; x++) {
        check_color("above a fade", canvas_pixel_at(&canvas, x, 99), 0xFFFF);
        check_color("below a fade", canvas_pixel_at(&canvas, x, 140), 0xFFFF);
        Color last = canvas_pixel_at(&canvas, x, 139);
        if (last >> 11 > (0x1234 >> 11) + 3) {
            check_color("the last row of a fade", last, 0x1234);
        }
    }
}

int main(void)
{
    shapes_match_dot_by_dot_drawing_in_every_strip();
    smooth_shapes_join_up_between_strips();
    a_ring_is_equally_heavy_all_along();
    a_label_at_full_size_is_plain_text();
    labels_join_up_between_strips();
    icons_stay_in_their_square_and_join_up();
    long_titles_fade_where_they_go_on();
    a_missing_cover_is_a_record_inside_its_square();
    covers_join_up_between_strips();
    a_cover_at_its_own_size_is_copied();
    a_fade_ends_in_the_background();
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
