#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    CARD_WATCH_AWAY_MS = 100,
    CARD_WATCH_SETTLE_MS = 700
};

typedef struct CardWatch {
    bool started;
    bool present;
    bool away;
    uint32_t since_ms;
} CardWatch;

bool card_watch_step(CardWatch *watch, bool present, uint32_t now_ms);
