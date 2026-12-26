#include "neodial/unlock.h"

#include "neodial/motion.h"

static int turned(const Unlock *unlock)
{
    return unlock->clicks < 0 ? -unlock->clicks : unlock->clicks;
}

void unlock_turn(Unlock *unlock, int direction, uint32_t now_ms)
{
    if (turned(unlock) < UNLOCK_CLICKS) {
        unlock->clicks += direction;
        unlock->last_click_ms = now_ms;
    }
}

bool unlock_update(Unlock *unlock, uint32_t now_ms, uint32_t fraction)
{
    if (turned(unlock) < UNLOCK_CLICKS && now_ms - unlock->last_click_ms >= UNLOCK_REST_MS) {
        unlock->clicks = 0;
    }
    int32_t target = turned(unlock) * MOTION_ONE / UNLOCK_CLICKS;
    unlock->shown = motion_approach(unlock->shown, target, fraction);
    return unlock->shown >= MOTION_ONE;
}

bool unlock_moving(const Unlock *unlock)
{
    return unlock->clicks != 0 || unlock->shown != 0;
}
