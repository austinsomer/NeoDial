#include "device/card_watch.h"

bool card_watch_step(CardWatch *watch, bool present, uint32_t now_ms)
{
    if (!watch->started || watch->present != present) {
        watch->started = true;
        watch->present = present;
        watch->since_ms = now_ms;
        return false;
    }
    uint32_t steady_ms = now_ms - watch->since_ms;
    if (!present) {
        watch->away = watch->away || steady_ms >= CARD_WATCH_AWAY_MS;
        return false;
    }
    if (!watch->away || steady_ms < CARD_WATCH_SETTLE_MS) {
        return false;
    }
    watch->away = false;
    return true;
}
