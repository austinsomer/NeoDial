#include "neodial/home.h"

#include "neodial/motion.h"

enum {
    FINE = 256,
    PULL = 400,
    DRAG = 30,
    STEP_MS = 8,
    LONGEST_MS = 100,
    SECOND_BITS = 10,
    CLOSE = 3 * FINE,
    SLOW = 40 * FINE
};

static void add(HomeSources *sources, HomeSource source, bool shown)
{
    if (shown) {
        sources->list[sources->count++] = source;
    }
}

HomeSources home_sources(bool playing, bool playlists, bool books, bool podcasts)
{
    HomeSources sources = {.count = 0};
    add(&sources, HOME_LIBRARY, true);
    add(&sources, HOME_PLAYLISTS, playlists);
    add(&sources, HOME_PLAYING, playing);
    add(&sources, HOME_RADIO, true);
    add(&sources, HOME_BOOKS, books);
    add(&sources, HOME_PODCASTS, podcasts);
    add(&sources, HOME_UTILITIES, true);
    add(&sources, HOME_SETTINGS, true);
    return sources;
}

int home_index_of(const Home *home, HomeSource source)
{
    for (int index = 0; index < home->sources.count; index++) {
        if (home->sources.list[index] == source) {
            return index;
        }
    }
    return -1;
}

static HomeSource nearest_shown(const Home *home, HomeSource source)
{
    if (home_index_of(home, source) >= 0) {
        return source;
    }
    return HOME_RADIO;
}

static int32_t resting_position(const Home *home)
{
    return home_index_of(home, home->selected) * MOTION_ONE;
}

int32_t home_distance(const Home *home, int32_t from, int32_t to)
{
    int32_t span = home->sources.count * MOTION_ONE;
    if (span <= 0) {
        return to - from;
    }
    int32_t away = (to - from) % span;
    if (away >= span / 2) {
        away -= span;
    } else if (away < -span / 2) {
        away += span;
    }
    return away;
}

static uint32_t since(uint32_t then_ms, uint32_t now_ms)
{
    int32_t passed = (int32_t)(now_ms - then_ms);
    return passed > 0 ? (uint32_t)passed : 0;
}

static void place(Home *home, int32_t position)
{
    home->position = position;
    home->ahead = 0;
    home->speed = 0;
}

static void swing(Home *home, uint32_t elapsed_ms)
{
    int32_t away = home->ahead;
    int32_t left = (int32_t)(elapsed_ms < LONGEST_MS ? elapsed_ms : LONGEST_MS);
    while (left > 0) {
        int32_t step = left < STEP_MS ? left : STEP_MS;
        int64_t push = (int64_t)away * PULL - (int64_t)home->speed * DRAG;
        home->speed += (int32_t)(push * step / (1 << SECOND_BITS));
        away -= (int32_t)((int64_t)home->speed * step / (1 << SECOND_BITS));
        left -= step;
    }
    if (away < CLOSE && away > -CLOSE && home->speed < SLOW && home->speed > -SLOW) {
        place(home, resting_position(home));
        return;
    }
    home->ahead = away;
    home->position = resting_position(home) - away / FINE;
}

void home_init(Home *home, HomeSources sources, HomeSource selected, uint32_t now_ms)
{
    *home = (Home){.sources = sources, .readout_since_ms = now_ms};
    home->selected = nearest_shown(home, selected);
    home->readout = home->selected;
    place(home, resting_position(home));
}

void home_set_sources(Home *home, HomeSources sources)
{
    home->sources = sources;
    home->selected = nearest_shown(home, home->selected);
    home->readout = nearest_shown(home, home->readout);
    home->position = resting_position(home) - home->ahead / FINE;
}

void home_point_at(Home *home, HomeSource source, uint32_t now_ms)
{
    home->selected = nearest_shown(home, source);
    home->readout = home->selected;
    home->readout_since_ms = now_ms;
    home->direction = 0;
    place(home, resting_position(home));
}

void home_turn(Home *home, int direction, uint32_t now_ms)
{
    int step = direction > 0 ? 1 : -1;
    int count = home->sources.count;
    if (home->selected == home->readout) {
        home->left_ms = now_ms;
    }
    home->selected =
        home->sources.list[(home_index_of(home, home->selected) + step + count) % count];
    home->direction = step;
    home->ahead += step * MOTION_ONE * FINE;
    home->last_click_ms = now_ms;
}

void home_update(Home *home, uint32_t now_ms, uint32_t elapsed_ms, bool still)
{
    home->still = still;
    uint32_t quiet = since(home->last_click_ms, now_ms);
    if (home->selected != home->readout && quiet > HOME_SETTLE_MS) {
        home->readout = home->selected;
        home->readout_since_ms = now_ms;
    }
    if (still) {
        place(home, resting_position(home));
    } else if (home_moving(home)) {
        swing(home, elapsed_ms);
    }
}

bool home_moving(const Home *home)
{
    return home->speed != 0 || home->ahead != 0;
}

uint8_t home_readout_alpha(const Home *home, uint32_t now_ms)
{
    if (home->selected != home->readout) {
        uint32_t gone = since(home->left_ms, now_ms);
        uint32_t lost = gone < HOME_DIM_MS ? gone : HOME_DIM_MS;
        return (uint8_t)(255 - lost * (255 - HOME_DIMMED_ALPHA) / HOME_DIM_MS);
    }
    uint32_t shown = now_ms - home->readout_since_ms;
    return shown >= HOME_FADE_MS ? 255 : (uint8_t)(shown * 255 / HOME_FADE_MS);
}

int home_readout_shift(const Home *home, uint32_t now_ms)
{
    uint32_t shown = now_ms - home->readout_since_ms;
    if (home->still || home->selected != home->readout || shown >= HOME_FADE_MS) {
        return 0;
    }
    int left = (int)(HOME_FADE_MS - shown);
    int square = left * left / HOME_FADE_MS;
    return home->direction * HOME_READOUT_SLIDE * square / HOME_FADE_MS * left / HOME_FADE_MS;
}

HomeSource home_wake_source(bool playing)
{
    return playing ? HOME_PLAYING : HOME_RADIO;
}
