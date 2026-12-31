#pragma once

#include <stdbool.h>
#include <stdint.h>

/* One long read from a drive, whose first data leaves while the rest still arrives. `pull` takes
   as many words as the drive holds right now, at most `count`, and returns how many, or
   READ_STREAM_FAILED. `finish` says whether everything pulled arrived intact. */
typedef struct ReadStreamDrive {
    bool (*begin)(uint32_t lba, uint32_t count);
    int32_t (*pull)(uint32_t *words, uint32_t count);
    bool (*finish)(void);
    void (*abort)(void);
} ReadStreamDrive;

enum {
    READ_STREAM_FAILED = -1
};

typedef struct ReadStream {
    const ReadStreamDrive *drive;
    uint32_t *ring;
    uint32_t capacity;
    uint32_t read;
    uint32_t used;
    uint32_t to_pull;
    bool open;
    bool active;
} ReadStream;

/* `capacity` is in bytes and a multiple of 4. `open` is true while the drive still reads,
   `active` until the last byte is released. */
bool read_stream_begin(ReadStream *stream, const ReadStreamDrive *drive, uint32_t *ring,
                       uint32_t capacity, uint32_t lba, uint32_t count);
bool read_stream_pump(ReadStream *stream);
/* The next `bytes` in one piece, or NULL while they are not all there. They stay put until they
   are released. Every piece but the last has to be the same part of the ring. */
const uint32_t *read_stream_peek(const ReadStream *stream, uint32_t bytes);
void read_stream_release(ReadStream *stream, uint32_t bytes);
void read_stream_abort(ReadStream *stream);
