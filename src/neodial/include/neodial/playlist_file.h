#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "library/library.h"

enum {
    PLAYLIST_FILE_PATH = 160,
    PLAYLIST_FILE_BUFFER = 512
};

typedef struct PlaylistFile {
    char path[PLAYLIST_FILE_PATH];
    uint32_t size;
    uint32_t end;
    uint32_t buffered;
    char buffer[PLAYLIST_FILE_BUFFER];
} PlaylistFile;

bool playlist_file_find(PlaylistFile *file, const char *name);
bool playlist_file_create(PlaylistFile *file, const char *name);
bool playlist_file_add(PlaylistFile *file, const Library *library, uint16_t track);
bool playlist_file_finish(PlaylistFile *file);
bool playlist_file_remove(PlaylistFile *file, const char *track_path, uint32_t earlier);
bool playlist_file_blank(PlaylistFile *file);
