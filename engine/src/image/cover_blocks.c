#include "image/cover_blocks.h"

#include <stdbool.h>

enum {
    CHANNELS = 3,
    POWER_STEPS = 4,
    AXIS_LIMIT = 1024,
    FITS = 3,
    LAST_INDEX = 3,
    BYTE_MAX = 255,
    FIVE_BITS = 31,
    SIX_BITS = 63
};

typedef struct Ends {
    int32_t high[CHANNELS];
    int32_t low[CHANNELS];
} Ends;

typedef struct Fit {
    uint16_t high;
    uint16_t low;
    uint32_t indices;
    uint32_t error;
} Fit;

static int32_t magnitude(int32_t value)
{
    return value < 0 ? -value : value;
}

static int32_t clamp(int32_t value, int32_t most)
{
    return value < 0 ? 0 : (value > most ? most : value);
}

static void covariance(const CoverPixel *pixels, int32_t spread[CHANNELS][CHANNELS])
{
    int32_t total[CHANNELS] = {0, 0, 0};
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        for (int channel = 0; channel < CHANNELS; channel++) {
            total[channel] += pixels[pixel].channel[channel];
        }
    }
    for (int row = 0; row < CHANNELS; row++) {
        for (int column = row; column < CHANNELS; column++) {
            int32_t sum = 0;
            for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
                sum += pixels[pixel].channel[row] * pixels[pixel].channel[column];
            }
            spread[row][column] = sum - total[row] * total[column] / COVER_BLOCK_PIXELS;
            spread[column][row] = spread[row][column];
        }
    }
}

static void shrink(int32_t *axis)
{
    int32_t most = 0;
    for (int channel = 0; channel < CHANNELS; channel++) {
        most = magnitude(axis[channel]) > most ? magnitude(axis[channel]) : most;
    }
    int32_t divisor = most / AXIS_LIMIT + 1;
    for (int channel = 0; channel < CHANNELS; channel++) {
        axis[channel] /= divisor;
    }
}

static void main_axis(const CoverPixel *pixels, int32_t *axis)
{
    int32_t spread[CHANNELS][CHANNELS];
    covariance(pixels, spread);
    int widest = 0;
    for (int channel = 1; channel < CHANNELS; channel++) {
        widest = spread[channel][channel] > spread[widest][widest] ? channel : widest;
    }
    for (int channel = 0; channel < CHANNELS; channel++) {
        axis[channel] = spread[widest][channel];
        for (int column = 0; column < CHANNELS; column++) {
            spread[channel][column] /= COVER_BLOCK_PIXELS;
        }
    }
    shrink(axis);
    for (int step = 0; step < POWER_STEPS; step++) {
        int32_t next[CHANNELS];
        for (int row = 0; row < CHANNELS; row++) {
            next[row] =
                spread[row][0] * axis[0] + spread[row][1] * axis[1] + spread[row][2] * axis[2];
        }
        for (int channel = 0; channel < CHANNELS; channel++) {
            axis[channel] = next[channel];
        }
        shrink(axis);
    }
}

static Ends furthest_apart(const CoverPixel *pixels)
{
    int32_t axis[CHANNELS];
    main_axis(pixels, axis);
    int highest = 0;
    int lowest = 0;
    int32_t high = INT32_MIN;
    int32_t low = INT32_MAX;
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        const uint8_t *channel = pixels[pixel].channel;
        int32_t along = channel[0] * axis[0] + channel[1] * axis[1] + channel[2] * axis[2];
        if (along > high) {
            high = along;
            highest = pixel;
        }
        if (along < low) {
            low = along;
            lowest = pixel;
        }
    }
    Ends ends;
    for (int channel = 0; channel < CHANNELS; channel++) {
        ends.high[channel] = pixels[highest].channel[channel];
        ends.low[channel] = pixels[lowest].channel[channel];
    }
    return ends;
}

static uint16_t packed(const int32_t *color)
{
    int32_t red = (color[0] * FIVE_BITS + BYTE_MAX / 2) / BYTE_MAX;
    int32_t green = (color[1] * SIX_BITS + BYTE_MAX / 2) / BYTE_MAX;
    int32_t blue = (color[2] * FIVE_BITS + BYTE_MAX / 2) / BYTE_MAX;
    return (uint16_t)(red << 11 | green << 5 | blue);
}

static void unpacked(uint16_t color, int32_t *out)
{
    out[0] = (color >> 11) * BYTE_MAX / FIVE_BITS;
    out[1] = (color >> 5 & SIX_BITS) * BYTE_MAX / SIX_BITS;
    out[2] = (color & FIVE_BITS) * BYTE_MAX / FIVE_BITS;
}

static Fit fit_between(const CoverPixel *pixels, const Ends *ends)
{
    Fit fit = {packed(ends->high), packed(ends->low), 0, 0};
    int32_t high[CHANNELS];
    int32_t low[CHANNELS];
    unpacked(fit.high, high);
    unpacked(fit.low, low);
    int32_t step[CHANNELS];
    int32_t length = 0;
    int32_t start = 0;
    int32_t level[LAST_INDEX + 1][CHANNELS];
    for (int channel = 0; channel < CHANNELS; channel++) {
        step[channel] = low[channel] - high[channel];
        length += step[channel] * step[channel];
        start += step[channel] * high[channel];
        for (int index = 0; index <= LAST_INDEX; index++) {
            level[index][channel] = high[channel] + step[channel] * index / LAST_INDEX;
        }
    }
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        const uint8_t *color = pixels[pixel].channel;
        int32_t along = color[0] * step[0] + color[1] * step[1] + color[2] * step[2] - start;
        int32_t sixths = 2 * LAST_INDEX * along;
        int index = (sixths > length) + (sixths > 3 * length) + (sixths > 5 * length);
        fit.indices |= (uint32_t)index << (2 * pixel);
        const int32_t *shown = level[index];
        for (int channel = 0; channel < CHANNELS; channel++) {
            int32_t off = shown[channel] - color[channel];
            fit.error += (uint32_t)(off * off);
        }
    }
    return fit;
}

static bool refine(const CoverPixel *pixels, uint32_t indices, Ends *ends)
{
    int32_t near_near = 0;
    int32_t far_far = 0;
    int32_t near_far = 0;
    int32_t near_sum[CHANNELS] = {0, 0, 0};
    int32_t far_sum[CHANNELS] = {0, 0, 0};
    for (int pixel = 0; pixel < COVER_BLOCK_PIXELS; pixel++) {
        int32_t far = (int32_t)(indices >> (2 * pixel) & LAST_INDEX);
        int32_t near = LAST_INDEX - far;
        near_near += near * near;
        far_far += far * far;
        near_far += near * far;
        for (int channel = 0; channel < CHANNELS; channel++) {
            near_sum[channel] += near * pixels[pixel].channel[channel];
            far_sum[channel] += far * pixels[pixel].channel[channel];
        }
    }
    int32_t scale = near_near * far_far - near_far * near_far;
    if (scale == 0) {
        return false;
    }
    for (int channel = 0; channel < CHANNELS; channel++) {
        int32_t high = near_sum[channel] * far_far - far_sum[channel] * near_far;
        int32_t low = far_sum[channel] * near_near - near_sum[channel] * near_far;
        ends->high[channel] = clamp(high * LAST_INDEX / scale, BYTE_MAX);
        ends->low[channel] = clamp(low * LAST_INDEX / scale, BYTE_MAX);
    }
    return true;
}

static void put16(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

void cover_block_encode(const CoverPixel *pixels, uint8_t *block)
{
    Ends ends = furthest_apart(pixels);
    Fit best = fit_between(pixels, &ends);
    for (int fits = 1; fits < FITS && refine(pixels, best.indices, &ends); fits++) {
        Fit latest = fit_between(pixels, &ends);
        if (latest.error >= best.error) {
            break;
        }
        best = latest;
    }
    put16(block, best.high);
    put16(block + 2, best.low);
    put16(block + 4, best.indices);
    put16(block + 6, best.indices >> 16);
}
