#include "neodial/playlist_index.h"

#include "hal/audio.h"
#include "hal/storage.h"
#include "hal/system.h"

enum {
    SECTION_TABLE = 8,
    SECTION_BYTES = 12,
    GROUP_BYTES = 12,
    LINK_BYTES = 2,
    LINKS_MOST = 0xFFFF,
    NAMES_BYTES = PLAYLIST_INDEX_SPARE * PLAYLIST_INDEX_NAME_BYTES
};

static void put16(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *bytes, uint32_t value)
{
    put16(bytes, value);
    put16(bytes + 2, value >> 16);
}

static void breathe(void)
{
    hal_audio_service();
    hal_system_keep_alive();
}

static bool put_bytes(uint32_t offset, const void *bytes, uint32_t length)
{
    return hal_file_write_at(LIBRARY_STORE_PATH, offset, bytes, length);
}

static bool move_bytes(PlaylistIndex *index, uint32_t from, uint32_t to, uint32_t length)
{
    for (uint32_t done = 0; done < length;) {
        uint32_t piece = length - done;
        piece = piece < sizeof index->buffer ? piece : (uint32_t)sizeof index->buffer;
        if (!hal_file_read(index->store->file, from + done, index->buffer, piece) ||
            !put_bytes(to + done, index->buffer, piece)) {
            return false;
        }
        done += piece;
        breathe();
    }
    return true;
}

static uint32_t used_bytes(const Library *library)
{
    uint32_t end = LIBRARY_HEADER_SIZE;
    for (int section = 0; section < LIBRARY_SECTION_COUNT; section++) {
        LibrarySectionInfo info = library->sections[section];
        uint32_t stop = info.offset + info.count * info.record_size;
        end = stop > end ? stop : end;
    }
    return (end + 3) & ~3u;
}

static uint32_t names_start(const PlaylistIndex *index)
{
    return index->links.offset - NAMES_BYTES;
}

static bool make_room(PlaylistIndex *index)
{
    const Library *library = &index->store->library;
    LibrarySectionInfo lists = index->lists;
    LibrarySectionInfo links = index->links;
    uint32_t base = used_bytes(library);
    index->lists.offset = base;
    index->links.offset = base + (lists.count + PLAYLIST_INDEX_SPARE) * GROUP_BYTES + NAMES_BYTES;
    index->strings.count = index->links.offset - index->strings.offset;
    if ((uint64_t)index->links.offset + links.count * LINK_BYTES > index->store->file.size) {
        return false;
    }
    return move_bytes(index, lists.offset, index->lists.offset, lists.count * GROUP_BYTES) &&
           move_bytes(index, links.offset, index->links.offset, links.count * LINK_BYTES);
}

bool playlist_index_open(PlaylistIndex *index, LibraryStore *store)
{
    const Library *library = &store->library;
    index->store = store;
    index->lists = library->sections[LIBRARY_PLAYLISTS];
    index->links = library->sections[LIBRARY_LINKS];
    index->strings = library->sections[LIBRARY_STRINGS];
    index->fingerprint = library_fingerprint(library);
    index->buffered = 0;
    return store->available && (index->lists.music == LIBRARY_EDITED || make_room(index));
}

static bool link_room(const PlaylistIndex *index, uint32_t more)
{
    uint64_t end =
        (uint64_t)index->links.offset + (uint64_t)(index->links.count + more) * LINK_BYTES;
    return end <= index->store->file.size;
}

static bool name_slot_used(const PlaylistIndex *index, uint32_t name)
{
    LibraryGroup group;
    for (uint32_t playlist = 0; playlist < index->lists.count; playlist++) {
        if (library_read_group(&index->store->library, LIBRARY_PLAYLISTS, playlist, &group) &&
            group.name == name) {
            return true;
        }
    }
    return false;
}

bool playlist_index_new(PlaylistIndex *index, const char *name)
{
    uint32_t room = (names_start(index) - index->lists.offset) / GROUP_BYTES;
    uint32_t slot = names_start(index);
    while (slot < index->links.offset && name_slot_used(index, slot - index->strings.offset)) {
        slot += PLAYLIST_INDEX_NAME_BYTES;
    }
    uint32_t length = 0;
    while (name[length] != '\0') {
        length++;
    }
    if (index->lists.count >= room || slot >= index->links.offset ||
        length >= PLAYLIST_INDEX_NAME_BYTES || !put_bytes(slot, name, length + 1)) {
        return false;
    }
    index->playlist = (uint16_t)index->lists.count++;
    index->group = (LibraryGroup){
        .name = slot - index->strings.offset, .first_link = index->links.count, .link_count = 0};
    return true;
}

bool playlist_index_extend(PlaylistIndex *index, uint16_t playlist)
{
    index->playlist = playlist;
    if (!library_read_group(&index->store->library, LIBRARY_PLAYLISTS, playlist, &index->group)) {
        return false;
    }
    LibraryGroup *group = &index->group;
    if (group->first_link + group->link_count == index->links.count) {
        return true;
    }
    uint32_t from = index->store->library.sections[LIBRARY_LINKS].offset;
    if (!link_room(index, group->link_count) ||
        !move_bytes(index, from + group->first_link * LINK_BYTES,
                    index->links.offset + index->links.count * LINK_BYTES,
                    group->link_count * (uint32_t)LINK_BYTES)) {
        return false;
    }
    group->first_link = index->links.count;
    index->links.count += group->link_count;
    return true;
}

static bool flush_links(PlaylistIndex *index)
{
    uint32_t count = index->buffered;
    index->buffered = 0;
    if (count == 0) {
        return true;
    }
    if (!put_bytes(index->links.offset + index->links.count * LINK_BYTES, index->buffer,
                   count * LINK_BYTES)) {
        return false;
    }
    index->links.count += count;
    index->group.link_count = (uint16_t)(index->group.link_count + count);
    return true;
}

bool playlist_index_add(PlaylistIndex *index, uint16_t track)
{
    if (!link_room(index, index->buffered + 1) ||
        index->group.link_count + index->buffered >= LINKS_MOST) {
        return false;
    }
    put16(index->buffer + index->buffered * LINK_BYTES, track);
    index->buffered++;
    return index->buffered * LINK_BYTES < sizeof index->buffer || flush_links(index);
}

bool playlist_index_remove(PlaylistIndex *index, uint16_t playlist, uint32_t position)
{
    index->playlist = playlist;
    if (!library_read_group(&index->store->library, LIBRARY_PLAYLISTS, playlist, &index->group) ||
        position >= index->group.link_count) {
        return false;
    }
    uint32_t from = index->store->library.sections[LIBRARY_LINKS].offset;
    uint32_t at = (index->group.first_link + position) * LINK_BYTES;
    uint32_t after = (index->group.link_count - position - 1u) * LINK_BYTES;
    index->group.link_count--;
    return move_bytes(index, from + at + LINK_BYTES, index->links.offset + at, after);
}

static void patch_section(uint8_t *header, LibrarySection section, LibrarySectionInfo info)
{
    uint8_t *entry = header + SECTION_TABLE + (int)section * SECTION_BYTES;
    put32(entry, info.offset);
    put32(entry + 4, info.count);
    put16(entry + 10, info.music);
}

static bool write_header(PlaylistIndex *index)
{
    uint8_t *header = index->buffer;
    if (!hal_file_read(index->store->file, 0, header, LIBRARY_HEADER_SIZE)) {
        return false;
    }
    index->lists.music = LIBRARY_EDITED;
    index->links.music = (uint16_t)index->fingerprint;
    index->strings.music = (uint16_t)(index->fingerprint >> 16);
    patch_section(header, LIBRARY_PLAYLISTS, index->lists);
    patch_section(header, LIBRARY_LINKS, index->links);
    patch_section(header, LIBRARY_STRINGS, index->strings);
    return put_bytes(0, header, LIBRARY_HEADER_SIZE);
}

bool playlist_index_finish(PlaylistIndex *index)
{
    uint8_t record[GROUP_BYTES] = {0};
    bool saved = flush_links(index);
    put32(record, index->group.name);
    put32(record + 4, index->group.first_link);
    put16(record + 8, index->group.link_count);
    saved = saved &&
            put_bytes(index->lists.offset + index->playlist * (uint32_t)GROUP_BYTES, record,
                      sizeof record) &&
            write_header(index);
    return library_store_open(index->store) && saved;
}
