#include "image/cover_grid.h"

#include <stddef.h>

#include "image/cover_blocks.h"

enum {
    Q8_ONE = 256,
    BYTE_MAX = 255,
    CHROMA_CENTER_Q8 = 128 * Q8_ONE,
    CR_TO_R = 91881,
    CB_TO_G = 22554,
    CR_TO_G = 46802,
    CB_TO_B = 116130,
    COEFFICIENT_SHIFT = 16,
    SUM_SHIFT = 12,
    MEAN_SHIFT = 7
};

typedef struct CoverAxis {
    uint32_t start;
    uint32_t span;
    uint32_t cells;
} CoverAxis;

typedef struct CoverSpan {
    uint32_t first;
    uint32_t count;
    uint16_t weights[COVER_GRID_SIZE];
} CoverSpan;

typedef struct CoverChannels {
    uint32_t first;
    uint32_t end;
} CoverChannels;

static uint32_t cells_of(uint32_t channel)
{
    return channel == 0 ? COVER_GRID_SIZE : COVER_GRID_HALF;
}

static int16_t *sums_of(CoverGrid *grid, uint32_t channel)
{
    uint32_t first = channel == 0 ? 0 : COVER_GRID_SIZE * COVER_GRID_SIZE;
    return grid->sums + first + (channel == 2 ? COVER_GRID_HALF * COVER_GRID_HALF : 0);
}

static void add_product(int16_t *sum, int32_t product)
{
    int32_t rounded = (product + (1 << (SUM_SHIFT - 1))) >> SUM_SHIFT;
    *sum = (int16_t)(uint16_t)((uint32_t)*sum + (uint32_t)rounded);
}

bool cover_grid_init(CoverGrid *grid, uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0 || width > COVER_GRID_LIMIT || height > COVER_GRID_LIMIT) {
        return false;
    }
    grid->span = width < height ? width : height;
    grid->start_x = (width - grid->span) / 2;
    grid->start_y = (height - grid->span) / 2;
    for (uint32_t channel = 0; channel < COVER_GRID_CHANNELS; channel++) {
        grid->sample_width[channel] = 1;
        grid->sample_height[channel] = 1;
    }
    for (uint32_t cell = 0; cell < COVER_GRID_CELLS; cell++) {
        grid->sums[cell] = 0;
    }
    return true;
}

void cover_grid_set_sampling(CoverGrid *grid, uint32_t channel, uint32_t width, uint32_t height)
{
    grid->sample_width[channel] = width;
    grid->sample_height[channel] = height;
}

static void axis_span(CoverAxis axis, uint32_t position, uint32_t length, CoverSpan *out)
{
    uint32_t window_low = axis.start * axis.cells;
    uint32_t window_high = window_low + axis.span * axis.cells;
    uint32_t low = position * axis.cells;
    uint32_t high = (position + length) * axis.cells;
    low = low > window_low ? low : window_low;
    high = high < window_high ? high : window_high;
    out->count = 0;
    if (low >= high) {
        return;
    }
    out->first = (low - window_low) / axis.span;
    uint32_t last = (high - window_low - 1) / axis.span;
    for (uint32_t cell = out->first; cell <= last; cell++) {
        uint32_t cell_low = window_low + cell * axis.span;
        uint32_t cell_high = cell_low + axis.span;
        uint32_t from = low > cell_low ? low : cell_low;
        uint32_t to = high < cell_high ? high : cell_high;
        out->weights[out->count++] = (uint16_t)((to - from) * COVER_GRID_WEIGHT_ONE / axis.span);
    }
}

static CoverAxis across(const CoverGrid *grid, uint32_t channel)
{
    return (CoverAxis){grid->start_x, grid->span, cells_of(channel)};
}

static CoverAxis down(const CoverGrid *grid, uint32_t channel)
{
    return (CoverAxis){grid->start_y, grid->span, cells_of(channel)};
}

bool cover_grid_touches(const CoverGrid *grid, CoverRect rect)
{
    uint32_t end_x = grid->start_x + grid->span;
    uint32_t end_y = grid->start_y + grid->span;
    return rect.x < end_x && rect.x + rect.width > grid->start_x && rect.y < end_y &&
           rect.y + rect.height > grid->start_y;
}

void cover_grid_add(CoverGrid *grid, uint32_t channel, CoverRect rect, int32_t value)
{
    CoverSpan x;
    CoverSpan y;
    axis_span(down(grid, channel), rect.y, rect.height, &y);
    if (y.count == 0) {
        return;
    }
    axis_span(across(grid, channel), rect.x, rect.width, &x);
    int16_t *sums = sums_of(grid, channel) + y.first * cells_of(channel) + x.first;
    for (uint32_t row = 0; row < y.count; row++) {
        int32_t row_value = value * (int32_t)y.weights[row];
        for (uint32_t column = 0; column < x.count; column++) {
            add_product(sums + column, row_value * (int32_t)x.weights[column]);
        }
        sums += cells_of(channel);
    }
}

void cover_grid_row_start(CoverGrid *grid)
{
    for (uint32_t channel = 0; channel < COVER_GRID_CHANNELS; channel++) {
        for (uint32_t cell = 0; cell < COVER_GRID_SIZE; cell++) {
            grid->row[channel][cell] = 0;
        }
    }
}

static void row_put(CoverGrid *grid, uint32_t cell, uint32_t weight, const int32_t *values,
                    CoverChannels channels)
{
    for (uint32_t channel = channels.first; channel < channels.end; channel++) {
        grid->row[channel][cell] += values[channel] * (int32_t)weight;
    }
}

static void row_add(CoverGrid *grid, uint32_t x, const int32_t *values, CoverChannels channels)
{
    uint32_t span = grid->span;
    uint32_t count = cells_of(channels.first);
    if (span < count) {
        CoverSpan cells;
        axis_span(across(grid, channels.first), x, 1, &cells);
        for (uint32_t cell = 0; cell < cells.count; cell++) {
            row_put(grid, cells.first + cell, cells.weights[cell], values, channels);
        }
        return;
    }
    uint32_t low = (x - grid->start_x) * count;
    uint32_t cell = low / span;
    uint32_t boundary = (cell + 1) * span;
    uint32_t high = low + count;
    uint32_t inside = high < boundary ? count : boundary - low;
    row_put(grid, cell, inside * COVER_GRID_WEIGHT_ONE / span, values, channels);
    if (high > boundary) {
        row_put(grid, cell + 1, (high - boundary) * COVER_GRID_WEIGHT_ONE / span, values, channels);
    }
}

void cover_grid_row_pixel(CoverGrid *grid, uint32_t x, const int32_t *color, uint32_t channels)
{
    if (channels == 1) {
        row_add(grid, x, color, (CoverChannels){0, 1});
        return;
    }
    int32_t red = color[0];
    int32_t green = color[1];
    int32_t blue = color[2];
    int32_t values[COVER_GRID_CHANNELS] = {
        (77 * red + 150 * green + 29 * blue + Q8_ONE / 2) >> 8,
        (128 * blue - 43 * red - 85 * green + CHROMA_CENTER_Q8 + Q8_ONE / 2) >> 8,
        (128 * red - 107 * green - 21 * blue + CHROMA_CENTER_Q8 + Q8_ONE / 2) >> 8,
    };
    row_add(grid, x, values, (CoverChannels){0, 1});
    row_add(grid, x, values, (CoverChannels){1, COVER_GRID_CHANNELS});
}

void cover_grid_row_finish(CoverGrid *grid, uint32_t y, uint32_t channels)
{
    for (uint32_t channel = 0; channel < channels; channel++) {
        CoverSpan rows;
        uint32_t cells = cells_of(channel);
        axis_span(down(grid, channel), y, 1, &rows);
        int16_t *sums = sums_of(grid, channel) + rows.first * cells;
        for (uint32_t row = 0; row < rows.count; row++) {
            for (uint32_t cell = 0; cell < cells; cell++) {
                add_product(sums + cell, grid->row[channel][cell] * (int32_t)rows.weights[row]);
            }
            sums += cells;
        }
    }
}

static void axis_totals(CoverAxis axis, uint32_t sample, uint32_t *totals)
{
    CoverSpan cells;
    for (uint32_t cell = 0; cell < axis.cells; cell++) {
        totals[cell] = 0;
    }
    for (uint32_t index = axis.start / sample; index * sample < axis.start + axis.span; index++) {
        axis_span(axis, index * sample, sample, &cells);
        for (uint32_t cell = 0; cell < cells.count; cell++) {
            totals[cells.first + cell] += cells.weights[cell];
        }
    }
}

static int32_t mean_q8(int32_t sum, uint32_t weight)
{
    int32_t divisor = (int32_t)(weight >> MEAN_SHIFT);
    if (divisor == 0) {
        return 0;
    }
    int32_t scaled = sum * (Q8_ONE << (SUM_SHIFT - MEAN_SHIFT));
    return (scaled + (scaled >= 0 ? divisor / 2 : -divisor / 2)) / divisor;
}

static uint8_t to_byte(int32_t q8)
{
    int32_t value = (q8 + Q8_ONE / 2) / Q8_ONE;
    if (q8 < 0) {
        return 0;
    }
    return (uint8_t)(value > BYTE_MAX ? BYTE_MAX : value);
}

static int32_t scaled(int32_t value, int32_t coefficient)
{
    int64_t product = (int64_t)value * coefficient;
    return (int32_t)(product / (1 << COEFFICIENT_SHIFT));
}

static CoverPixel pixel_of(CoverColor color, const int32_t *q8)
{
    if (color == COVER_COLOR_GRAY) {
        uint8_t gray = to_byte(q8[0]);
        return (CoverPixel){{gray, gray, gray}};
    }
    if (color == COVER_COLOR_RGB) {
        return (CoverPixel){{to_byte(q8[0]), to_byte(q8[1]), to_byte(q8[2])}};
    }
    int32_t cb = q8[1] - CHROMA_CENTER_Q8;
    int32_t cr = q8[2] - CHROMA_CENTER_Q8;
    int32_t red = q8[0] + scaled(cr, CR_TO_R);
    int32_t green = q8[0] - scaled(cb, CB_TO_G) - scaled(cr, CR_TO_G);
    int32_t blue = q8[0] + scaled(cb, CB_TO_B);
    return (CoverPixel){{to_byte(red), to_byte(green), to_byte(blue)}};
}

static uint32_t used_channels(CoverColor color)
{
    return color == COVER_COLOR_GRAY ? 1 : COVER_GRID_CHANNELS;
}

typedef struct CoverPlace {
    uint32_t channel;
    uint32_t size;
    uint32_t left;
    uint32_t top;
} CoverPlace;

static int32_t mean_at(CoverGrid *grid, uint32_t channel, uint32_t size, uint32_t x, uint32_t y)
{
    uint32_t cells = cells_of(channel);
    uint32_t across_count = cells > size ? cells / size : 1;
    uint32_t left = x * cells / size;
    uint32_t top = y * cells / size;
    const int16_t *sums = sums_of(grid, channel);
    int32_t sum = 0;
    uint32_t weight = 0;
    for (uint32_t row = top; row < top + across_count; row++) {
        for (uint32_t column = left; column < left + across_count; column++) {
            sum += sums[row * cells + column];
            weight += grid->totals_x[channel][column] * grid->totals_y[channel][row];
        }
    }
    return mean_q8(sum, weight);
}

static void block_colors(CoverGrid *grid, CoverPlace place, int32_t *q8)
{
    uint32_t repeat = place.size > COVER_GRID_HALF ? place.size / COVER_GRID_HALF : 1;
    for (uint32_t pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        uint32_t x = pixel % COVER_BLOCK_SIDE;
        uint32_t y = pixel / COVER_BLOCK_SIDE;
        uint32_t source = y / repeat * repeat * COVER_BLOCK_SIDE + x / repeat * repeat;
        q8[pixel] = source < pixel
                        ? q8[source]
                        : mean_at(grid, place.channel, place.size, place.left + x, place.top + y);
    }
}

static void encode_blocks(CoverGrid *grid, CoverColor color, uint32_t size, uint8_t *blocks)
{
    CoverPixel pixels[COVER_BLOCK_PIXELS];
    int32_t q8[COVER_GRID_CHANNELS] = {0, 0, 0};
    int32_t color_at[COVER_GRID_CHANNELS][COVER_BLOCK_PIXELS];
    for (uint32_t top = 0; top < size; top += COVER_BLOCK_SIDE) {
        for (uint32_t left = 0; left < size; left += COVER_BLOCK_SIDE) {
            for (uint32_t channel = 1; channel < used_channels(color); channel++) {
                block_colors(grid, (CoverPlace){channel, size, left, top}, color_at[channel]);
            }
            for (uint32_t pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
                uint32_t x = left + pixel % COVER_BLOCK_SIDE;
                uint32_t y = top + pixel / COVER_BLOCK_SIDE;
                q8[0] = mean_at(grid, 0, size, x, y);
                for (uint32_t channel = 1; channel < used_channels(color); channel++) {
                    q8[channel] = color_at[channel][pixel];
                }
                pixels[pixel] = pixel_of(color, q8);
            }
            cover_block_encode(pixels, blocks);
            blocks += COVER_BLOCK_BYTES;
        }
    }
}

void cover_grid_render(CoverGrid *grid, CoverColor color, uint8_t *full, uint8_t *half)
{
    for (uint32_t channel = 0; channel < used_channels(color); channel++) {
        axis_totals(across(grid, channel), grid->sample_width[channel], grid->totals_x[channel]);
        axis_totals(down(grid, channel), grid->sample_height[channel], grid->totals_y[channel]);
    }
    encode_blocks(grid, color, COVER_GRID_SIZE, full);
    encode_blocks(grid, color, COVER_GRID_HALF, half);
}
