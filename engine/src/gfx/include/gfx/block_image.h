#pragma once

#include <stdint.h>

#include "gfx/color.h"

enum {
    BLOCK_IMAGE_MOST = 240
};

typedef struct BlockImage {
    const uint8_t *blocks;
    int size;
} BlockImage;

void block_image_row(BlockImage image, int y, int first, int count, Color *row);
