#include "neodial/playlist_file.h"

#include "core/string_builder.h"
#include "hal/audio.h"
#include "hal/storage.h"
#include "hal/system.h"
#include "neodial/catalog.h"

enum {
    LINE_BYTES = 256,
    TRACK_PATH_BYTES = 512,
    SECOND_MS = 1000,
    NO_OFFSET = -1
};

static const char FOLDER[] = "/Playlists/";

static void breathe(void)
{
    hal_audio_service();
    hal_system_keep_alive();
}

static bool is_blank(char character)
{
    return character == '\0' || character == ' ' || character == '\t' || character == '\r' ||
           character == '\n';
}

static uint32_t content_end(PlaylistFile *file, HalFile handle)
{
    uint32_t end = file->size;
    while (end > 0) {
        uint32_t piece = end < sizeof file->buffer ? end : (uint32_t)sizeof file->buffer;
        if (!hal_file_read(handle, end - piece, file->buffer, piece)) {
            return file->size;
        }
        for (; piece > 0 && is_blank(file->buffer[piece - 1]); piece--) {
            end--;
        }
        if (piece > 0) {
            break;
        }
        breathe();
    }
    return end;
}

static bool open_path(PlaylistFile *file, const char *folder, const char *name, const char *ending)
{
    StringBuilder path = string_builder_make(file->path, sizeof file->path);
    string_builder_append(&path, folder);
    string_builder_append(&path, name);
    string_builder_append(&path, ending);
    HalFile handle;
    if (path.overflowed || !hal_file_open(&handle, file->path)) {
        return false;
    }
    file->size = handle.size;
    file->buffered = 0;
    file->end = content_end(file, handle);
    hal_file_close(&handle);
    return true;
}

bool playlist_file_find(PlaylistFile *file, const char *name)
{
    static const char *const FOLDERS[] = {FOLDER, "/"};
    static const char *const ENDINGS[] = {".m3u8", ".m3u"};
    for (int place = 0; place < 4; place++) {
        if (open_path(file, FOLDERS[place / 2], name, ENDINGS[place % 2]) && file->end > 0) {
            return true;
        }
    }
    return false;
}

static bool flush(PlaylistFile *file)
{
    uint32_t stop = file->end + file->buffered;
    if (file->buffered == 0) {
        return true;
    }
    if (stop > file->size) {
        HalReserveResult grown = hal_file_grow(file->path, stop);
        if (grown != HAL_RESERVE_CREATED && grown != HAL_RESERVE_EXISTS) {
            return false;
        }
        file->size = stop;
    }
    bool written = hal_file_write_at(file->path, file->end, file->buffer, file->buffered);
    file->end = stop;
    file->buffered = 0;
    breathe();
    return written;
}

static bool put_text(PlaylistFile *file, const char *text)
{
    for (; *text != '\0'; text++) {
        if (file->buffered == sizeof file->buffer && !flush(file)) {
            return false;
        }
        file->buffer[file->buffered++] = *text;
    }
    return true;
}

static bool fill_blank(PlaylistFile *file, uint32_t from)
{
    for (uint32_t index = 0; index < sizeof file->buffer; index++) {
        file->buffer[index] = '\n';
    }
    for (uint32_t at = from; at < file->size;) {
        uint32_t piece = file->size - at;
        piece = piece < sizeof file->buffer ? piece : (uint32_t)sizeof file->buffer;
        if (!hal_file_write_at(file->path, at, file->buffer, piece)) {
            return false;
        }
        at += piece;
        breathe();
    }
    file->end = from;
    return true;
}

bool playlist_file_blank(PlaylistFile *file)
{
    return fill_blank(file, 0);
}

bool playlist_file_create(PlaylistFile *file, const char *name)
{
    static const char HEADER[] = "#EXTM3U";
    if (!open_path(file, FOLDER, name, ".m3u8")) {
        if (hal_file_reserve(file->path, sizeof HEADER) != HAL_RESERVE_CREATED) {
            return false;
        }
        file->size = sizeof HEADER;
        file->end = 0;
        file->buffered = 0;
    }
    return file->end == 0 && put_text(file, HEADER);
}

bool playlist_file_add(PlaylistFile *file, const Library *library, uint16_t track)
{
    LibraryTrack record;
    CatalogTrack facts;
    char path[TRACK_PATH_BYTES];
    char seconds[12];
    if (!library_read_track(library, track, &record) || !catalog_track(library, track, &facts) ||
        !library_read_string(library, record.path, path, sizeof path)) {
        return false;
    }
    StringBuilder length = string_builder_make(seconds, sizeof seconds);
    string_builder_append_unsigned(&length, record.duration_ms / SECOND_MS);
    const char *parts[] = {"\n#EXTINF:", seconds,     ",",     facts.artist,
                           " - ",        facts.title, "\n../", path};
    for (uint32_t part = 0; part < sizeof parts / sizeof parts[0]; part++) {
        if (!put_text(file, parts[part])) {
            return false;
        }
    }
    return true;
}

bool playlist_file_finish(PlaylistFile *file)
{
    return put_text(file, "\n") && flush(file);
}

typedef struct Scan {
    PlaylistFile *file;
    HalFile handle;
    uint32_t start;
    uint32_t length;
} Scan;

typedef struct Found {
    uint32_t score;
    uint32_t start;
    uint32_t end;
} Found;

static int byte_at(Scan *scan, uint32_t offset)
{
    PlaylistFile *file = scan->file;
    if (offset >= file->size) {
        return NO_OFFSET;
    }
    if (offset < scan->start || offset >= scan->start + scan->length) {
        uint32_t left = file->size - offset;
        scan->start = offset;
        scan->length = left < sizeof file->buffer ? left : (uint32_t)sizeof file->buffer;
        if (!hal_file_read(scan->handle, offset, file->buffer, scan->length)) {
            scan->length = 0;
            return NO_OFFSET;
        }
        breathe();
    }
    return (uint8_t)file->buffer[offset - scan->start];
}

static char folded(char character)
{
    if (character == '\\') {
        return '/';
    }
    return character >= 'A' && character <= 'Z' ? (char)(character - 'A' + 'a') : character;
}

static uint32_t shared_folders(const char *line, uint32_t line_length, const char *path)
{
    uint32_t path_length = 0;
    while (path[path_length] != '\0') {
        path_length++;
    }
    uint32_t score = 0;
    while (line_length > 0 && path_length > 0 &&
           folded(line[line_length - 1]) == folded(path[path_length - 1])) {
        line_length--;
        path_length--;
        score += folded(path[path_length]) == '/' ? 1u : 0u;
    }
    bool line_done = line_length == 0 || folded(line[line_length - 1]) == '/';
    bool path_done = path_length == 0 || path[path_length - 1] == '/';
    return score + (line_done && path_done ? 1u : 0u);
}

static uint32_t read_line(Scan *scan, uint32_t offset, char *line, uint32_t *length)
{
    *length = 0;
    int value = byte_at(scan, offset);
    for (; value != NO_OFFSET && value != '\n' && value != '\r'; value = byte_at(scan, ++offset)) {
        if (*length == LINE_BYTES) {
            for (uint32_t index = 1; index < LINE_BYTES; index++) {
                line[index - 1] = line[index];
            }
            (*length)--;
        }
        line[(*length)++] = (char)value;
    }
    while (*length > 0 && is_blank(line[*length - 1])) {
        (*length)--;
    }
    return value == NO_OFFSET ? offset : offset + 1;
}

static bool is_comment(Scan *scan, uint32_t offset)
{
    return byte_at(scan, offset) == '#';
}

static bool is_song_note(const char *line, uint32_t length)
{
    static const char NOTE[] = "#EXTINF";
    if (length < sizeof NOTE - 1) {
        return false;
    }
    for (uint32_t index = 0; index < sizeof NOTE - 1; index++) {
        if (line[index] != NOTE[index]) {
            return false;
        }
    }
    return true;
}

static Found find_song(Scan *scan, const char *track_path, uint32_t wanted, uint32_t skip)
{
    char line[LINE_BYTES];
    Found best = {.score = 0};
    uint32_t note = 0;
    bool noted = false;
    for (uint32_t offset = 0; offset < scan->file->end;) {
        uint32_t length = 0;
        uint32_t start = offset;
        bool comment = is_comment(scan, offset);
        offset = read_line(scan, offset, line, &length);
        if (length == 0) {
            continue;
        }
        if (comment) {
            noted = is_song_note(line, length);
            note = start;
            continue;
        }
        uint32_t score = shared_folders(line, length, track_path);
        if (wanted == 0 && score > best.score) {
            best.score = score;
        } else if (wanted != 0 && score == wanted && skip-- == 0) {
            return (Found){.score = score, .start = noted ? note : start, .end = offset};
        }
        noted = false;
    }
    return best;
}

static bool close_gap(PlaylistFile *file, HalFile handle, Found gap)
{
    uint32_t to = gap.start;
    for (uint32_t from = gap.end; from < file->end;) {
        uint32_t piece = file->end - from;
        piece = piece < sizeof file->buffer ? piece : (uint32_t)sizeof file->buffer;
        if (!hal_file_read(handle, from, file->buffer, piece) ||
            !hal_file_write_at(file->path, to, file->buffer, piece)) {
            return false;
        }
        from += piece;
        to += piece;
        breathe();
    }
    return fill_blank(file, to);
}

bool playlist_file_remove(PlaylistFile *file, const char *track_path, uint32_t earlier)
{
    Scan scan = {.file = file};
    if (!hal_file_open(&scan.handle, file->path)) {
        return false;
    }
    Found best = find_song(&scan, track_path, 0, 0);
    bool removed = false;
    if (best.score > 0) {
        Found gap = find_song(&scan, track_path, best.score, earlier);
        removed = gap.end > gap.start && close_gap(file, scan.handle, gap);
    }
    hal_file_close(&scan.handle);
    return removed;
}
