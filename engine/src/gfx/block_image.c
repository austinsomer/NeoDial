#include "gfx/block_image.h"

#include <stddef.h>

enum {
    BLOCK_BYTES = 8,
    NEAR_WEIGHT = 21,
    FAR_WEIGHT = 11,
    WEIGHT_BITS = 5
};

#define SPREAD_MASK 0x07E0F81Fu
#define SPREAD_HALF 0x02008010u

static uint32_t spread(uint32_t color)
{
    return (color | color << 16) & SPREAD_MASK;
}

static Color between(uint32_t near, uint32_t far)
{
    uint32_t sum = near * NEAR_WEIGHT + far * FAR_WEIGHT + SPREAD_HALF;
    uint32_t mixed = sum >> WEIGHT_BITS & SPREAD_MASK;
    return (Color)(mixed | mixed >> 16);
}

void block_image_row(BlockImage image, int y, int first, int count, Color *row)
{
    const uint8_t *line = image.blocks + (size_t)(y / 4) * (size_t)(image.size / 4) * BLOCK_BYTES;
    int end = first + count;
    int x = first;
    while (x < end) {
        const uint8_t *block = line + (size_t)(x / 4) * BLOCK_BYTES;
        uint32_t high = (uint32_t)block[0] | (uint32_t)block[1] << 8;
        uint32_t low = (uint32_t)block[2] | (uint32_t)block[3] << 8;
        uint32_t indices = (uint32_t)block[4 + y % 4] >> (2 * (x % 4));
        Color colors[4] = {(Color)high, between(spread(high), spread(low)),
                           between(spread(low), spread(high)), (Color)low};
        do {
            *row++ = colors[indices & 3u];
            indices >>= 2;
            x++;
        } while (x < end && x % 4 != 0);
    }
}
