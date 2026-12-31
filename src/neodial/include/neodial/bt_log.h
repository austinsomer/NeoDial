#pragma once

#include <stdint.h>

#include "engine/player.h"

#ifdef NEODIAL_BLUETOOTH_LOG
void bt_log_step(const Player *player, uint32_t now_ms);
#else
static inline void bt_log_step(const Player *player, uint32_t now_ms)
{
    (void)player;
    (void)now_ms;
}
#endif
