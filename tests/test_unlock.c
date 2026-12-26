#include "check.h"
#include "neodial/motion.h"
#include "neodial/unlock.h"

enum {
    FRAME_MS = 16
};

static bool settle(Unlock *unlock, uint32_t from_ms, uint32_t for_ms)
{
    bool open = false;
    for (uint32_t passed = 0; passed <= for_ms; passed += FRAME_MS) {
        open =
            unlock_update(unlock, from_ms + passed, motion_ease_fraction(FRAME_MS, false)) || open;
    }
    return open;
}

static void a_few_clicks_only_show_progress(void)
{
    Unlock unlock = {.clicks = 0};
    CHECK(!unlock_moving(&unlock));
    for (int click = 0; click < UNLOCK_CLICKS - 1; click++) {
        unlock_turn(&unlock, 1, 1000);
    }
    CHECK(!settle(&unlock, 1000, 500));
    CHECK(unlock.shown > MOTION_ONE / 2);
    CHECK(unlock.shown < MOTION_ONE);
    CHECK(unlock_moving(&unlock));
}

static void enough_clicks_either_way_unlock_once_the_progress_is_full(void)
{
    for (int direction = -1; direction <= 1; direction += 2) {
        Unlock unlock = {.clicks = 0};
        for (int click = 0; click < UNLOCK_CLICKS + 5; click++) {
            unlock_turn(&unlock, direction, 1000);
        }
        CHECK_EQUAL(direction * UNLOCK_CLICKS, unlock.clicks);
        CHECK(!unlock_update(&unlock, 1000, motion_ease_fraction(FRAME_MS, false)));
        CHECK(settle(&unlock, 1000, 600));
    }
}

static void turning_back_takes_progress_away(void)
{
    Unlock unlock = {.clicks = 0};
    for (int click = 0; click < 5; click++) {
        unlock_turn(&unlock, 1, 1000);
    }
    for (int click = 0; click < 5; click++) {
        unlock_turn(&unlock, -1, 1000);
    }
    CHECK_EQUAL(0, unlock.clicks);
}

static void resting_springs_back_to_locked(void)
{
    Unlock unlock = {.clicks = 0};
    unlock_turn(&unlock, 1, 1000);
    unlock_turn(&unlock, 1, 1000);
    CHECK(!settle(&unlock, 1000, UNLOCK_REST_MS - FRAME_MS));
    CHECK_EQUAL(2, unlock.clicks);
    CHECK(!settle(&unlock, 1000 + UNLOCK_REST_MS, 1000));
    CHECK(!unlock_moving(&unlock));
}

static void a_finished_turn_still_opens_after_a_pause(void)
{
    Unlock unlock = {.clicks = 0};
    for (int click = 0; click < UNLOCK_CLICKS; click++) {
        unlock_turn(&unlock, 1, 1000);
    }
    CHECK(unlock_update(&unlock, 1000 + 2 * UNLOCK_REST_MS, MOTION_FRACTION_ONE));
}

int main(void)
{
    CHECK_RUN(a_few_clicks_only_show_progress,
              enough_clicks_either_way_unlock_once_the_progress_is_full,
              turning_back_takes_progress_away, resting_springs_back_to_locked,
              a_finished_turn_still_opens_after_a_pause);
}
