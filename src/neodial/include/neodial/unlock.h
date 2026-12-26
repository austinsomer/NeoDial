#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    UNLOCK_CLICKS = 8,
    UNLOCK_REST_MS = 700
};

typedef struct Unlock {
    int clicks;
    int32_t shown;
    uint32_t last_click_ms;
} Unlock;

void unlock_turn(Unlock *unlock, int direction, uint32_t now_ms);
bool unlock_update(Unlock *unlock, uint32_t now_ms, uint32_t fraction);
bool unlock_moving(const Unlock *unlock);
