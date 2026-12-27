#include <stdint.h>
#include <stdlib.h>

#include "check.h"
#include "gfx/block_image.h"
#include "image/cover_blocks.h"
#include "image/cover_grid.h"

enum {
    FULL = COVER_GRID_SIZE,
    HALF = COVER_GRID_HALF
};

static uint8_t full_blocks[COVER_GRID_FULL_BYTES];
static uint8_t half_blocks[COVER_GRID_HALF_BYTES];
static uint16_t full[FULL * FULL];
static uint16_t half[HALF * HALF];

static uint16_t rgb565(uint32_t red, uint32_t green, uint32_t blue)
{
    return (uint16_t)((red >> 3) << 11 | (green >> 2) << 5 | (blue >> 3));
}

static void render(CoverGrid *grid, CoverColor color)
{
    cover_grid_render(grid, color, full_blocks, half_blocks);
    for (int y = 0; y < FULL; y++) {
        block_image_row((BlockImage){full_blocks, FULL}, y, 0, FULL, full + y * FULL);
    }
    for (int y = 0; y < HALF; y++) {
        block_image_row((BlockImage){half_blocks, HALF}, y, 0, HALF, half + y * HALF);
    }
}

static bool near(uint16_t got, uint16_t expected)
{
    int red = (got >> 11) - (expected >> 11);
    int green = (got >> 5 & 0x3F) - (expected >> 5 & 0x3F);
    int blue = (got & 0x1F) - (expected & 0x1F);
    return red >= -1 && red <= 1 && green >= -1 && green <= 1 && blue >= -1 && blue <= 1;
}

static CoverGrid *new_grid(uint32_t width, uint32_t height)
{
    CoverGrid *grid = malloc(sizeof *grid);
    CHECK(cover_grid_init(grid, width, height));
    return grid;
}

static void add_pixel(CoverGrid *grid, uint32_t x, uint32_t y, int32_t red, int32_t green,
                      int32_t blue)
{
    int32_t values[3] = {red, green, blue};
    for (uint32_t channel = 0; channel < 3; channel++) {
        cover_grid_add(grid, channel, (CoverRect){x, y, 1, 1}, values[channel]);
    }
}

static void a_uniform_image_renders_uniform_covers(void)
{
    CoverGrid *grid = new_grid(300, 300);
    for (uint32_t y = 0; y < 300; y++) {
        for (uint32_t x = 0; x < 300; x++) {
            add_pixel(grid, x, y, 100, 150, 200);
        }
    }
    render(grid, COVER_COLOR_RGB);
    uint32_t off = 0;
    for (uint32_t pixel = 0; pixel < FULL * FULL; pixel++) {
        off += !near(full[pixel], rgb565(100, 150, 200)) || full[pixel] != full[0];
    }
    for (uint32_t pixel = 0; pixel < HALF * HALF; pixel++) {
        off += half[pixel] != full[0];
    }
    CHECK_EQUAL(0, off);
    free(grid);
}

static void the_crop_keeps_the_centered_square(void)
{
    CoverGrid *grid = new_grid(360, 240);
    for (uint32_t y = 0; y < 240; y++) {
        for (uint32_t x = 0; x < 360; x++) {
            bool inside = x >= 60 && x < 300;
            bool left = x < 180;
            add_pixel(grid, x, y, inside && left ? 255 : 0, 0, inside && !left ? 255 : 0);
        }
    }
    render(grid, COVER_COLOR_RGB);
    CHECK_EQUAL(rgb565(255, 0, 0), full[0]);
    CHECK_EQUAL(rgb565(255, 0, 0), full[119]);
    CHECK_EQUAL(rgb565(0, 0, 255), full[120]);
    CHECK_EQUAL(rgb565(0, 0, 255), full[FULL * 239 + 239]);
    CHECK_EQUAL(rgb565(255, 0, 0), half[59]);
    CHECK_EQUAL(rgb565(0, 0, 255), half[60]);
    free(grid);
}

static void a_block_of_two_colors_is_kept_exactly(void)
{
    CoverPixel pixels[COVER_BLOCK_PIXELS];
    uint8_t block[COVER_BLOCK_BYTES];
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        pixels[pixel] =
            pixel * 7 % 3 == 0 ? (CoverPixel){{255, 255, 0}} : (CoverPixel){{0, 0, 255}};
    }
    cover_block_encode(pixels, block);
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        uint16_t color = 0;
        block_image_row((BlockImage){block, 4}, pixel / 4, pixel % 4, 1, &color);
        CHECK_EQUAL(pixel * 7 % 3 == 0 ? rgb565(255, 255, 0) : rgb565(0, 0, 255), color);
    }
}

static void a_ramp_of_gray_stays_close(void)
{
    CoverPixel pixels[COVER_BLOCK_PIXELS];
    uint8_t block[COVER_BLOCK_BYTES];
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        uint8_t gray = (uint8_t)(40 + pixel * 6);
        pixels[pixel] = (CoverPixel){{gray, gray, gray}};
    }
    cover_block_encode(pixels, block);
    uint32_t off = 0;
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        uint16_t color = 0;
        block_image_row((BlockImage){block, 4}, pixel / 4, pixel % 4, 1, &color);
        int green = (color >> 5 & 0x3F) * 255 / 63;
        off += abs(green - pixels[pixel].channel[1]) > 20;
    }
    CHECK_EQUAL(0, off);
}

static double reference_cell(uint32_t span, uint32_t cell, const uint8_t *row)
{
    double low = (double)cell * span / (double)FULL;
    double high = (double)(cell + 1) * span / (double)FULL;
    double sum = 0.0;
    for (uint32_t x = (uint32_t)low; x < span && x < high; x++) {
        double from = x > low ? x : low;
        double to = x + 1.0 < high ? x + 1.0 : high;
        sum += row[x] * (to - from);
    }
    return sum / (high - low);
}

static void an_uneven_ratio_matches_an_exact_area_average(void)
{
    enum {
        SPAN = 500
    };
    static uint8_t row[SPAN];
    for (uint32_t x = 0; x < SPAN; x++) {
        row[x] = (uint8_t)(x * 255 / SPAN);
    }
    CoverGrid *grid = new_grid(SPAN, SPAN);
    for (uint32_t y = 0; y < SPAN; y++) {
        for (uint32_t x = 0; x < SPAN; x++) {
            add_pixel(grid, x, y, row[x], row[x], row[x]);
        }
    }
    render(grid, COVER_COLOR_GRAY);
    uint32_t off = 0;
    for (uint32_t cell = 0; cell < FULL; cell++) {
        double expected = reference_cell(SPAN, cell, row);
        int32_t got = (full[FULL * 52 + cell] >> 5 & 0x3F) * 255 / 63;
        off += got - expected > 6 || expected - got > 6;
    }
    CHECK_EQUAL(0, off);
    free(grid);
}

static void a_small_image_is_scaled_up_by_repeating_pixels(void)
{
    CoverGrid *grid = new_grid(60, 60);
    for (uint32_t y = 0; y < 60; y++) {
        for (uint32_t x = 0; x < 60; x++) {
            add_pixel(grid, x, y, (int32_t)(x * 4), (int32_t)(y * 4), 0);
        }
    }
    render(grid, COVER_COLOR_RGB);
    CHECK(near(full[FULL * 80 + 40], rgb565(40, 80, 0)));
    CHECK_EQUAL(full[FULL * 80 + 40], full[FULL * 83 + 43]);
    CHECK_EQUAL(rgb565(40, 80, 0) >> 11, half[HALF * 40 + 20] >> 11);
    free(grid);
}

static void half_resolution_chroma_converts_to_rgb(void)
{
    CoverGrid *grid = new_grid(64, 64);
    cover_grid_set_sampling(grid, 1, 2, 2);
    cover_grid_set_sampling(grid, 2, 2, 2);
    for (uint32_t y = 0; y < 64; y++) {
        for (uint32_t x = 0; x < 64; x++) {
            cover_grid_add(grid, 0, (CoverRect){x, y, 1, 1}, 76);
        }
    }
    for (uint32_t y = 0; y < 32; y++) {
        for (uint32_t x = 0; x < 32; x++) {
            cover_grid_add(grid, 1, (CoverRect){2 * x, 2 * y, 2, 2}, 85);
            cover_grid_add(grid, 2, (CoverRect){2 * x, 2 * y, 2, 2}, 255);
        }
    }
    render(grid, COVER_COLOR_YCBCR);
    uint16_t red = full[FULL * 128 + 140];
    CHECK((red >> 11) >= 30);
    CHECK((red >> 5 & 0x3F) <= 2);
    CHECK((red & 0x1F) <= 1);
    CHECK_EQUAL(red, half[HALF * 64 + 70]);
    free(grid);
}

static void rectangles_outside_the_crop_do_not_touch_it(void)
{
    CoverGrid *grid = new_grid(300, 200);
    CHECK(!cover_grid_touches(grid, (CoverRect){0, 0, 50, 200}));
    CHECK(cover_grid_touches(grid, (CoverRect){0, 0, 51, 1}));
    CHECK(!cover_grid_touches(grid, (CoverRect){250, 0, 8, 8}));
    CHECK(cover_grid_touches(grid, (CoverRect){249, 199, 8, 8}));
    CHECK(!cover_grid_init(grid, 0, 10));
    CHECK(!cover_grid_init(grid, 20000, 10));
    free(grid);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_uniform_image_renders_uniform_covers),
        TEST_CASE(the_crop_keeps_the_centered_square),
        TEST_CASE(a_block_of_two_colors_is_kept_exactly),
        TEST_CASE(a_ramp_of_gray_stays_close),
        TEST_CASE(an_uneven_ratio_matches_an_exact_area_average),
        TEST_CASE(a_small_image_is_scaled_up_by_repeating_pixels),
        TEST_CASE(half_resolution_chroma_converts_to_rgb),
        TEST_CASE(rectangles_outside_the_crop_do_not_touch_it),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
