#pragma once

#include <stdbool.h>
#include <stdint.h>

/* One long write to a drive, fed while its data still arrives. `push` takes as many words as
   the drive has room for right now and returns how many, or WRITE_STREAM_FAILED. */
typedef struct WriteStreamDrive {
    bool (*begin)(uint32_t lba, uint32_t count);
    int32_t (*push)(const uint32_t *words, uint32_t count);
    bool (*finish)(void);
    void (*abort)(void);
} WriteStreamDrive;

enum {
    WRITE_STREAM_FAILED = -1
};

typedef struct WriteStream {
    const WriteStreamDrive *drive;
    uint32_t *ring;
    uint32_t capacity;
    uint32_t read;
    uint32_t used;
    bool open;
} WriteStream;

/* `capacity` is in bytes and a multiple of 4. */
void write_stream_init(WriteStream *stream, const WriteStreamDrive *drive, uint32_t *ring,
                       uint32_t capacity);
bool write_stream_begin(WriteStream *stream, uint32_t lba, uint32_t count);
bool write_stream_put(WriteStream *stream, const uint8_t *bytes, uint32_t count);
bool write_stream_pump(WriteStream *stream);
bool write_stream_finish(WriteStream *stream);
void write_stream_abort(WriteStream *stream);
