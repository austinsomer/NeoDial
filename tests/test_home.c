#include "check.h"
#include "neodial/home.h"
#include "neodial/motion.h"

static Home playing_home(void)
{
    Home home;
    home_init(&home, home_sources(true, false, false, false), HOME_PLAYING, 0);
    return home;
}

static void sources_follow_the_spec_order_and_hide_what_is_missing(void)
{
    HomeSources all = home_sources(true, true, true, true);
    CHECK_EQUAL(8, all.count);
    CHECK_EQUAL(HOME_LIBRARY, all.list[0]);
    CHECK_EQUAL(HOME_PLAYLISTS, all.list[1]);
    CHECK_EQUAL(HOME_UTILITIES, all.list[6]);
    CHECK_EQUAL(HOME_SETTINGS, all.list[7]);
    HomeSources bare = home_sources(false, false, false, false);
    CHECK_EQUAL(4, bare.count);
    CHECK_EQUAL(HOME_LIBRARY, bare.list[0]);
    CHECK_EQUAL(HOME_RADIO, bare.list[1]);
}

static void each_click_moves_one_source(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    CHECK_EQUAL(HOME_RADIO, home.selected);
    home_turn(&home, 1, 200);
    CHECK_EQUAL(HOME_UTILITIES, home.selected);
}

static void opposite_clicks_cancel_out(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    home_turn(&home, -1, 150);
    CHECK_EQUAL(HOME_PLAYING, home.selected);
    home_update(&home, 160, 10, false);
    CHECK_EQUAL(MOTION_ONE, home.position);
}

static Home home_on(HomeSource source)
{
    Home home;
    home_init(&home, home_sources(true, false, false, false), source, 0);
    return home;
}

static void turning_on_from_settings_wraps_round_to_library(void)
{
    Home home = home_on(HOME_SETTINGS);
    home_turn(&home, 1, 100);
    CHECK_EQUAL(HOME_LIBRARY, home.selected);
}

static void turning_back_from_library_wraps_round_to_settings(void)
{
    Home home = home_on(HOME_LIBRARY);
    home_turn(&home, -1, 100);
    CHECK_EQUAL(HOME_SETTINGS, home.selected);
}

static void a_whole_turn_comes_back_to_the_same_source(void)
{
    Home home = playing_home();
    for (uint32_t click = 0; click < 5; click++) {
        home_turn(&home, 1, 100 + click * 10);
    }
    CHECK_EQUAL(HOME_PLAYING, home.selected);
}

static uint32_t run(Home *home, uint32_t from_ms, uint32_t for_ms, uint32_t frame_ms)
{
    for (uint32_t now = from_ms + frame_ms; now <= from_ms + for_ms; now += frame_ms) {
        home_update(home, now, frame_ms, false);
    }
    return from_ms + for_ms;
}

static void turning_past_the_end_keeps_going_the_same_way(void)
{
    Home home = home_on(HOME_SETTINGS);
    home_turn(&home, 1, 100);
    home_update(&home, 130, 30, false);
    CHECK(home_distance(&home, 4 * MOTION_ONE, home.position) > 0);
    CHECK(home_distance(&home, home.position, 0) > 0);
    (void)run(&home, 130, 1000, 33);
    CHECK_EQUAL(0, home.position);
    CHECK(!home_moving(&home));
}

static void a_fast_spin_never_turns_back(void)
{
    Home home = home_on(HOME_LIBRARY);
    uint32_t now = 100;
    int32_t before = home.position;
    for (int click = 0; click < 30; click++) {
        home_turn(&home, 1, now);
        home_update(&home, now + 33, 33, false);
        now += 33;
        CHECK(home_distance(&home, before, home.position) >= 0);
        before = home.position;
    }
}

static void the_dial_swings_a_little_past_and_settles(void)
{
    for (uint32_t frame = 16; frame <= 60; frame += 11) {
        Home home = home_on(HOME_LIBRARY);
        home_turn(&home, 1, 100);
        int32_t furthest = 0;
        for (uint32_t now = 100 + frame; now < 700; now += frame) {
            home_update(&home, now, frame, false);
            furthest = home.position > furthest ? home.position : furthest;
        }
        CHECK(furthest > MOTION_ONE);
        CHECK(furthest < MOTION_ONE * 21 / 20);
        CHECK_EQUAL(MOTION_ONE, home.position);
        CHECK(!home_moving(&home));
    }
}

static void every_click_travels_the_same(void)
{
    Home home = home_on(HOME_LIBRARY);
    uint32_t now = 100;
    for (int click = 1; click <= 3; click++) {
        home_turn(&home, 1, now);
        now = run(&home, now, 60, 20);
        CHECK(home_distance(&home, (click - 1) * MOTION_ONE, home.position) > MOTION_ONE / 5);
        now = run(&home, now, 600, 20);
        CHECK_EQUAL(click * MOTION_ONE, home.position);
    }
}

static void new_sources_do_not_stop_the_dial(void)
{
    Home home = home_on(HOME_RADIO);
    home_turn(&home, 1, 100);
    home_update(&home, 130, 30, false);
    int32_t left = home_distance(&home, home.position, 3 * MOTION_ONE);
    home_set_sources(&home, home_sources(true, true, false, false));
    CHECK_EQUAL(left, home_distance(&home, home.position, 4 * MOTION_ONE));
    CHECK(home_moving(&home));
}

static void with_less_motion_the_dial_jumps(void)
{
    Home home = home_on(HOME_LIBRARY);
    home_turn(&home, 1, 100);
    home_update(&home, 110, 10, true);
    CHECK_EQUAL(MOTION_ONE, home.position);
    home_update(&home, 300, 190, true);
    CHECK_EQUAL(HOME_PLAYING, home.readout);
    CHECK_EQUAL(0, home_readout_shift(&home, 300));
}

static void distances_wrap_round_the_dial(void)
{
    Home home = playing_home();
    CHECK_EQUAL(MOTION_ONE, home_distance(&home, 4 * MOTION_ONE, 0));
    CHECK_EQUAL(-MOTION_ONE, home_distance(&home, 0, 4 * MOTION_ONE));
    CHECK_EQUAL(MOTION_ONE, home_distance(&home, 0, MOTION_ONE));
}

static void the_readout_changes_only_once_the_pointer_settles(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    CHECK_EQUAL(255, home_readout_alpha(&home, 100));
    CHECK(home_readout_alpha(&home, 145) < 255);
    home_turn(&home, 1, 120);
    home_update(&home, 270, 150, false);
    CHECK_EQUAL(HOME_PLAYING, home.readout);
    CHECK_EQUAL(HOME_DIMMED_ALPHA, home_readout_alpha(&home, 270));
    home_update(&home, 281, 11, false);
    CHECK_EQUAL(HOME_UTILITIES, home.readout);
    CHECK_EQUAL(0, home_readout_alpha(&home, 281));
    CHECK_EQUAL(255, home_readout_alpha(&home, 281 + HOME_FADE_MS));
}

static void the_readout_slides_in_from_where_you_turn(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    home_update(&home, 300, 100, false);
    CHECK_EQUAL(HOME_READOUT_SLIDE, home_readout_shift(&home, 300));
    CHECK_EQUAL(0, home_readout_shift(&home, 300 + HOME_FADE_MS));
    home_turn(&home, -1, 700);
    home_update(&home, 900, 100, false);
    CHECK_EQUAL(-HOME_READOUT_SLIDE, home_readout_shift(&home, 900));
}

static void a_click_timed_after_the_frame_does_not_settle(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 105);
    home_update(&home, 100, 10, false);
    CHECK_EQUAL(HOME_PLAYING, home.readout);
    CHECK_EQUAL(255, home_readout_alpha(&home, 100));
}

static void waking_points_at_playing_or_radio(void)
{
    CHECK_EQUAL(HOME_PLAYING, home_wake_source(true));
    CHECK_EQUAL(HOME_RADIO, home_wake_source(false));
    Home home;
    home_init(&home, home_sources(false, false, false, false), HOME_PLAYING, 0);
    CHECK_EQUAL(HOME_RADIO, home.selected);
}

static void a_source_that_disappears_moves_the_pointer_to_radio(void)
{
    Home home = playing_home();
    home_set_sources(&home, home_sources(false, false, false, false));
    CHECK_EQUAL(HOME_RADIO, home.selected);
    CHECK_EQUAL(MOTION_ONE, home.position);
}

int main(void)
{
    CHECK_RUN(sources_follow_the_spec_order_and_hide_what_is_missing, each_click_moves_one_source,
              opposite_clicks_cancel_out, turning_on_from_settings_wraps_round_to_library,
              turning_back_from_library_wraps_round_to_settings,
              a_whole_turn_comes_back_to_the_same_source,
              turning_past_the_end_keeps_going_the_same_way, a_fast_spin_never_turns_back,
              the_dial_swings_a_little_past_and_settles, every_click_travels_the_same,
              new_sources_do_not_stop_the_dial, with_less_motion_the_dial_jumps,
              distances_wrap_round_the_dial, the_readout_changes_only_once_the_pointer_settles,
              the_readout_slides_in_from_where_you_turn,
              a_click_timed_after_the_frame_does_not_settle, waking_points_at_playing_or_radio,
              a_source_that_disappears_moves_the_pointer_to_radio);
}
