#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    GLIDE_WAIT_MS = 1000,
    GLIDE_PIXEL_MS = 30,
    GLIDE_HOLD_MS = 1500,
    GLIDE_BACK_SPEED = 4,
    GLIDE_ROUNDS = 2
};

typedef struct Glide {
    uint32_t key;
    uint32_t since_ms;
    int travel;
    int shown;
} Glide;

int glide_offset(int travel, uint32_t elapsed_ms);
void glide_follow(Glide *glide, uint32_t key, int travel, uint32_t now_ms);
void glide_restart(Glide *glide, uint32_t now_ms);
bool glide_due(const Glide *glide, uint32_t now_ms);
