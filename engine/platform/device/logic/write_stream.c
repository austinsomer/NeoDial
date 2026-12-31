#include "device/write_stream.h"

#include <stddef.h>

#include "device/word_copy.h"

void write_stream_init(WriteStream *stream, const WriteStreamDrive *drive, uint32_t *ring,
                       uint32_t capacity)
{
    *stream = (WriteStream){.drive = drive, .ring = ring, .capacity = capacity};
}

bool write_stream_begin(WriteStream *stream, uint32_t lba, uint32_t count)
{
    stream->read = 0;
    stream->used = 0;
    stream->open = stream->drive->begin(lba, count);
    return stream->open;
}

void write_stream_abort(WriteStream *stream)
{
    if (stream->open) {
        stream->open = false;
        stream->drive->abort();
    }
}

bool write_stream_pump(WriteStream *stream)
{
    while (stream->open && stream->used >= 4) {
        uint32_t run = stream->capacity - stream->read;
        uint32_t words = (stream->used < run ? stream->used : run) / 4;
        int32_t taken = stream->drive->push(stream->ring + stream->read / 4, words);
        if (taken < 0) {
            write_stream_abort(stream);
            return false;
        }
        stream->read = (stream->read + (uint32_t)taken * 4) % stream->capacity;
        stream->used -= (uint32_t)taken * 4;
        if ((uint32_t)taken < words) {
            break;
        }
    }
    return stream->open;
}

static void copy_in(uint8_t *to, const uint8_t *from, uint32_t count)
{
    if ((((uintptr_t)to | (uintptr_t)from | count) & 3u) == 0) {
        word_copy((uint32_t *)(void *)to, (const uint32_t *)(const void *)from, count / 4);
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        to[index] = from[index];
    }
}

bool write_stream_put(WriteStream *stream, const uint8_t *bytes, uint32_t count)
{
    while (stream->open && count > 0) {
        uint32_t write = (stream->read + stream->used) % stream->capacity;
        uint32_t room = stream->capacity - stream->used;
        uint32_t run = stream->capacity - write;
        uint32_t part = room < run ? room : run;
        part = part < count ? part : count;
        copy_in((uint8_t *)stream->ring + write, bytes, part);
        stream->used += part;
        bytes += part;
        count -= part;
        if (!write_stream_pump(stream)) {
            return false;
        }
    }
    return stream->open;
}

bool write_stream_finish(WriteStream *stream)
{
    while (stream->open && stream->used >= 4) {
        if (!write_stream_pump(stream)) {
            return false;
        }
    }
    if (!stream->open || stream->used > 0) {
        write_stream_abort(stream);
        return false;
    }
    stream->open = false;
    return stream->drive->finish();
}
