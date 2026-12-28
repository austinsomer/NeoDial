#include <string.h>

#include "check.h"
#include "neodial/home_view.h"
#include "neodial/motion.h"
#include "neodial/now_playing.h"
#include "neodial/window.h"

enum {
    WIDTH = 240,
    HEIGHT = 320,
    STRIP = 32,
    ART = COLOR_RGB(0xB9, 0x47, 0x2F),
    ART_ROW = 80,
    TITLE_ROW = 172,
    SHOWN_MS = 1000
};

static Color whole[WIDTH * HEIGHT];
static Color other[WIDTH * HEIGHT];

static HomeView view_of(PaletteKind kind)
{
    return (HomeView){.palette = palette_of(kind),
                      .clock = "14:41",
                      .battery_percent = 80,
                      .playing = {.playing = true,
                                  .title = "A song",
                                  .detail = "Someone",
                                  .position_ms = 60000,
                                  .duration_ms = 240000,
                                  .art = {.placeholder = ART}}};
}

static Home home_on(HomeSource source)
{
    Home home;
    home_init(&home, home_sources(true, true, true, true), source, 0);
    return home;
}

static void draw_whole(const Home *home, const HomeView *view, uint32_t now_ms)
{
    Canvas canvas = canvas_make(whole, (Rect){0, 0, WIDTH, HEIGHT});
    home_view_draw(&canvas, home, view, now_ms);
}

static void playing_draws_the_same_in_strips(void)
{
    window_follow(window_load());
    for (int kind = 0; kind < PALETTE_COUNT; kind++) {
        HomeView view = view_of((PaletteKind)kind);
        Home home = home_on(HOME_PLAYING);
        uint32_t now_ms = kind % 2 == 0 ? SHOWN_MS : HOME_FADE_MS / 2;
        home.direction = 1;
        draw_whole(&home, &view, now_ms);
        for (int top = 0; top < HEIGHT; top += STRIP) {
            Canvas strip = canvas_make(other + top * WIDTH, (Rect){0, top, WIDTH, STRIP});
            home_view_draw(&strip, &home, &view, now_ms);
        }
        CHECK(memcmp(whole, other, sizeof whole) == 0);
    }
}

static void the_cover_fills_the_width_and_ends_above_the_title(void)
{
    window_follow(window_load());
    HomeView view = view_of(PALETTE_HIFI);
    Home home = home_on(HOME_PLAYING);
    draw_whole(&home, &view, SHOWN_MS);
    CHECK_EQUAL(ART, whole[ART_ROW * WIDTH]);
    CHECK_EQUAL(ART, whole[ART_ROW * WIDTH + WIDTH - 1]);
    CHECK_EQUAL(view.palette->bg, whole[0]);
    CHECK_EQUAL(view.palette->bg, whole[TITLE_ROW * WIDTH]);
}

static void the_cover_starts_hidden_and_fades_in(void)
{
    window_follow(window_load());
    HomeView view = view_of(PALETTE_HIFI);
    Home home = home_on(HOME_PLAYING);
    draw_whole(&home, &view, 0);
    CHECK_EQUAL(view.palette->bg, whole[ART_ROW * WIDTH]);
    draw_whole(&home, &view, HOME_FADE_MS / 2);
    CHECK(whole[ART_ROW * WIDTH] != view.palette->bg && whole[ART_ROW * WIDTH] != ART);
}

static void draw_rising(Color *pixels, const Home *home, const HomeView *view, bool spectrum,
                        int32_t risen)
{
    static const Meter METER;
    static NowPlaying screen;
    screen.now = (NowPlayingEntry){.valid = true, .art = view->playing.art};
    strcpy(screen.now.track.title, view->playing.title);
    strcpy(screen.now.track.artist, view->playing.detail);
    NowPlayingLook look = {.palette = view->palette,
                           .meter = &METER,
                           .battery_percent = view->battery_percent,
                           .home = risen,
                           .clock = view->clock,
                           .state = {.playing = true,
                                     .spectrum = spectrum,
                                     .position_ms = view->playing.position_ms,
                                     .duration_ms = view->playing.duration_ms,
                                     .context = "SONGS",
                                     .format = "MP3"}};
    for (int top = 0; top < HEIGHT; top += STRIP) {
        Canvas strip = canvas_make(pixels + top * WIDTH, (Rect){0, top, WIDTH, STRIP});
        now_playing_draw(&strip, &screen, look);
        home_view_draw_rising(&strip, home, view->palette, risen);
    }
}

static void now_playing_ends_up_exactly_as_home(void)
{
    window_follow(window_load());
    for (int kind = 0; kind < PALETTE_COUNT; kind++) {
        HomeView view = view_of((PaletteKind)kind);
        Home home = home_on(HOME_PLAYING);
        draw_whole(&home, &view, SHOWN_MS);
        draw_rising(other, &home, &view, kind % 2 == 0, MOTION_ONE);
        CHECK(memcmp(whole, other, sizeof whole) == 0);
    }
}

static void the_cover_stays_still_while_the_dial_rises(void)
{
    window_follow(window_load());
    HomeView view = view_of(PALETTE_HIFI);
    Home home = home_on(HOME_PLAYING);
    draw_rising(whole, &home, &view, false, 0);
    for (int32_t risen = 0; risen <= MOTION_ONE; risen += MOTION_ONE / 8) {
        draw_rising(other, &home, &view, false, risen);
        CHECK(memcmp(whole + ART_ROW * WIDTH, other + ART_ROW * WIDTH, WIDTH * sizeof whole[0]) ==
              0);
    }
}

static void only_a_long_playing_title_glides(void)
{
    HomeView view = view_of(PALETTE_HIFI);
    Home home = home_on(HOME_PLAYING);
    CHECK_EQUAL(0, home_view_hidden(&home, &view));
    strcpy(view.playing.title, "A song with a title far too long for the screen (Remix)");
    CHECK(home_view_hidden(&home, &view) > 0);
    home = home_on(HOME_LIBRARY);
    CHECK_EQUAL(0, home_view_hidden(&home, &view));
}

int main(void)
{
    CHECK_RUN(playing_draws_the_same_in_strips, the_cover_fills_the_width_and_ends_above_the_title,
              the_cover_starts_hidden_and_fades_in, now_playing_ends_up_exactly_as_home,
              the_cover_stays_still_while_the_dial_rises, only_a_long_playing_title_glides);
}
