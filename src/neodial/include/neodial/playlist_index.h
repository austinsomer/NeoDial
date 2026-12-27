#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/library_store.h"

enum {
    PLAYLIST_INDEX_SPARE = 32,
    PLAYLIST_INDEX_NAME_BYTES = 64,
    PLAYLIST_INDEX_BUFFER = 256
};

typedef struct PlaylistIndex {
    LibraryStore *store;
    LibrarySectionInfo lists;
    LibrarySectionInfo links;
    LibrarySectionInfo strings;
    uint32_t fingerprint;
    uint16_t playlist;
    LibraryGroup group;
    uint32_t buffered;
    uint8_t buffer[PLAYLIST_INDEX_BUFFER];
} PlaylistIndex;

bool playlist_index_open(PlaylistIndex *index, LibraryStore *store);
bool playlist_index_new(PlaylistIndex *index, const char *name);
bool playlist_index_extend(PlaylistIndex *index, uint16_t playlist);
bool playlist_index_add(PlaylistIndex *index, uint16_t track);
bool playlist_index_remove(PlaylistIndex *index, uint16_t playlist, uint32_t position);
bool playlist_index_finish(PlaylistIndex *index);
