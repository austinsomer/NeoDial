#pragma once

#include <stdint.h>

enum {
    COVER_BLOCK_SIDE = 4,
    COVER_BLOCK_PIXELS = COVER_BLOCK_SIDE * COVER_BLOCK_SIDE,
    COVER_BLOCK_BYTES = 8
};

typedef struct CoverPixel {
    uint8_t channel[3];
} CoverPixel;

void cover_block_encode(const CoverPixel *pixels, uint8_t *block);
