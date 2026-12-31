#include "device/read_stream.h"

#include <stddef.h>

enum {
    SECTOR_BYTES = 512
};

bool read_stream_begin(ReadStream *stream, const ReadStreamDrive *drive, uint32_t *ring,
                       uint32_t capacity, uint32_t lba, uint32_t count)
{
    *stream = (ReadStream){
        .drive = drive, .ring = ring, .capacity = capacity, .to_pull = count * SECTOR_BYTES};
    stream->open = drive->begin(lba, count);
    stream->active = stream->open;
    return stream->open;
}

void read_stream_abort(ReadStream *stream)
{
    stream->active = false;
    if (stream->open) {
        stream->open = false;
        stream->drive->abort();
    }
}

static uint32_t least(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

bool read_stream_pump(ReadStream *stream)
{
    if (!stream->open) {
        return true;
    }
    uint32_t write = (stream->read + stream->used) % stream->capacity;
    uint32_t room = least(stream->capacity - stream->used, stream->capacity - write);
    uint32_t words = least(room, stream->to_pull) / 4;
    if (words > 0) {
        int32_t pulled = stream->drive->pull(stream->ring + write / 4, words);
        if (pulled < 0) {
            read_stream_abort(stream);
            return false;
        }
        stream->used += (uint32_t)pulled * 4;
        stream->to_pull -= (uint32_t)pulled * 4;
    }
    if (stream->to_pull == 0) {
        stream->open = false;
        stream->active = stream->drive->finish();
        return stream->active;
    }
    return true;
}

const uint32_t *read_stream_peek(const ReadStream *stream, uint32_t bytes)
{
    bool there = stream->active && bytes <= stream->used;
    return there && bytes <= stream->capacity - stream->read ? stream->ring + stream->read / 4
                                                             : NULL;
}

void read_stream_release(ReadStream *stream, uint32_t bytes)
{
    if (!stream->active) {
        return;
    }
    stream->read = (stream->read + bytes) % stream->capacity;
    stream->used -= bytes;
    stream->active = stream->open || stream->used > 0;
}
