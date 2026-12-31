#pragma once

#include <stdint.h>

/* Unrolled word loops: over USB every word of a copy passes through three of them. */
#define WORD_COPY_EIGHT(step)                                                                      \
    do {                                                                                           \
        step(0);                                                                                   \
        step(1);                                                                                   \
        step(2);                                                                                   \
        step(3);                                                                                   \
        step(4);                                                                                   \
        step(5);                                                                                   \
        step(6);                                                                                   \
        step(7);                                                                                   \
    } while (0)

static inline void word_copy(uint32_t *to, const uint32_t *from, uint32_t count)
{
#define WORD_STEP(index) to[index] = from[index]
    for (; count >= 8; count -= 8, to += 8, from += 8) {
        WORD_COPY_EIGHT(WORD_STEP);
    }
#undef WORD_STEP
    while (count-- > 0) {
        *to++ = *from++;
    }
}

static inline void word_copy_to_port(volatile uint32_t *port, const uint32_t *from, uint32_t count)
{
#define WORD_STEP(index) *port = from[index]
    for (; count >= 8; count -= 8, from += 8) {
        WORD_COPY_EIGHT(WORD_STEP);
    }
#undef WORD_STEP
    while (count-- > 0) {
        *port = *from++;
    }
}

static inline void word_copy_from_port(uint32_t *to, const volatile uint32_t *port, uint32_t count)
{
#define WORD_STEP(index) to[index] = *port
    for (; count >= 8; count -= 8, to += 8) {
        WORD_COPY_EIGHT(WORD_STEP);
    }
#undef WORD_STEP
    while (count-- > 0) {
        *to++ = *port;
    }
}
