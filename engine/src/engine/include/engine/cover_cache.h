#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/block_image.h"
#include "hal/storage.h"
#include "library/covers.h"
#include "library/library.h"

enum {
    COVER_CACHE_SLOTS = 5
};

typedef enum CoverState {
    COVER_EMPTY,
    COVER_LOADED,
    COVER_MISSING
} CoverState;

typedef struct CoverSlot {
    int position;
    uint16_t album;
    CoverState state;
    uint8_t blocks[COVER_HALF_BYTES];
} CoverSlot;

typedef struct CoverCache {
    const Library *library;
    HalFile file;
    Covers covers;
    bool available;
    CoverSlot halves[COVER_CACHE_SLOTS];
    uint16_t full_album;
    CoverState full_state;
    uint8_t full[COVER_FULL_BYTES];
} CoverCache;

extern const char COVER_CACHE_PATH[];

void cover_cache_open(CoverCache *cache, const Library *library);
void cover_cache_close(CoverCache *cache);
CoverState cover_cache_half(const CoverCache *cache, int position, uint16_t album,
                            BlockImage *image);
CoverState cover_cache_full(const CoverCache *cache, uint16_t album, BlockImage *image);
bool cover_cache_has_cover(CoverCache *cache, uint16_t album);
bool cover_cache_load_half(CoverCache *cache, int position, uint16_t album);
bool cover_cache_load_full(CoverCache *cache, uint16_t album);
