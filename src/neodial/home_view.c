#include "neodial/home_view.h"

#include "core/string_builder.h"
#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/home_dial.h"
#include "neodial/home_playing.h"
#include "neodial/meter.h"
#include "neodial/motion.h"
#include "radio/band.h"

enum {
    READOUT_BOTTOM = 208,
    LABEL_X = 16,
    ROW_NAME_WIDTH = 174,
    LABEL_BASELINE = 49,
    CENTRE_X = 120,
    COVER_SIDE = 240,
    BAR_LEFT = 14,
    BAR_WIDTH = 212,
    BAR_HEIGHT = 3,
    DIAL_TRAVEL = 114,
    PLAYING_WIDTH = 222,
    RADIO_BAND_Y = 140,
    RADIO_PIXELS = 8,
    RADIO_REACH = 13
};

static const char *const SOURCE_NAMES[HOME_SOURCE_COUNT] = {
    [HOME_LIBRARY] = "Library",     [HOME_PLAYLISTS] = "Playlists", [HOME_PLAYING] = "Playing",
    [HOME_RADIO] = "Radio",         [HOME_BOOKS] = "Books",         [HOME_PODCASTS] = "Podcasts",
    [HOME_UTILITIES] = "Utilities", [HOME_SETTINGS] = "Settings",
};

typedef struct Readout {
    const Canvas *screen;
    Canvas *canvas;
    const HomeView *view;
    uint8_t alpha;
} Readout;

const char *home_source_name(HomeSource source)
{
    return SOURCE_NAMES[source];
}

static Color faded(const Readout *readout, Color color)
{
    return draw_fade(readout->view->palette->bg, color, readout->alpha);
}

static void text(const Readout *readout, DrawText style, Point baseline, const char *value)
{
    style.color = faded(readout, style.color);
    draw_text(readout->canvas, style, baseline, value);
}

static void label(const Readout *readout, const char *value)
{
    DrawText style = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = readout->view->palette->mute, .max_width = 208};
    text(readout, style, (Point){LABEL_X, LABEL_BASELINE}, value);
}

static void playing_cover(const Readout *readout)
{
    Color bg = readout->view->palette->bg;
    Canvas canvas = canvas_clipped(readout->screen, (Rect){0, 0, COVER_SIDE, HOME_PLAYING_SOLID});
    cover_draw(&canvas, readout->view->playing.art, (Point){CENTRE_X, COVER_SIDE / 2}, COVER_SIDE);
    cover_fade(&canvas, (CoverFade){HOME_PLAYING_CLEAR, HOME_PLAYING_SOLID, DRAW_OPAQUE, bg});
    cover_fade_status(&canvas, bg, DRAW_OPAQUE);
    cover_dim(&canvas, bg, DRAW_OPAQUE - readout->alpha);
}

static void playing_bar(const Readout *readout)
{
    const HomePlaying *playing = &readout->view->playing;
    Palette palette = *readout->view->palette;
    palette.ink = faded(readout, palette.ink);
    palette.faint = faded(readout, palette.faint);
    int played = BAR_LEFT;
    if (playing->duration_ms > 0) {
        uint32_t position = playing->position_ms < playing->duration_ms ? playing->position_ms
                                                                        : playing->duration_ms;
        played += (int)((uint64_t)position * BAR_WIDTH / playing->duration_ms);
    }
    meter_draw_bar(readout->canvas, (Rect){BAR_LEFT, HOME_PLAYING_BAR_Y, BAR_WIDTH, BAR_HEIGHT},
                   played, &palette);
    canvas_fill_rect(readout->canvas, (Rect){played - 1, HOME_PLAYING_BAR_Y - 5, 2, 12},
                     faded(readout, palette.acc));
}

static DrawText playing_style(const Font *font, Color color, int glide)
{
    return (DrawText){.font = font,
                      .color = color,
                      .align = DRAW_CENTER,
                      .max_width = PLAYING_WIDTH,
                      .glide = glide};
}

int home_view_hidden(const Home *home, const HomeView *view)
{
    if (home->readout != HOME_PLAYING || home->selected != HOME_PLAYING) {
        return 0;
    }
    int title = draw_text_hidden(playing_style(&FONT_NEODIAL_MEDIUM_15, 0, 0), view->playing.title);
    int detail =
        draw_text_hidden(playing_style(&FONT_NEODIAL_REGULAR_12, 0, 0), view->playing.detail);
    return title > detail ? title : detail;
}

static void playing_readout(const Readout *readout)
{
    const HomeView *view = readout->view;
    playing_cover(readout);
    playing_bar(readout);
    text(readout, playing_style(&FONT_NEODIAL_MEDIUM_15, view->palette->ink, view->glide),
         (Point){CENTRE_X, HOME_PLAYING_TITLE_Y}, view->playing.title);
    text(readout, playing_style(&FONT_NEODIAL_REGULAR_12, view->palette->mute, view->glide),
         (Point){CENTRE_X, HOME_PLAYING_DETAIL_Y}, view->playing.detail);
}

static void settings_row(const Readout *readout, int row, const char *key, const char *value)
{
    const Palette *palette = readout->view->palette;
    int baseline = 74 + row * 24;
    DrawText name = {
        .font = &FONT_NEODIAL_REGULAR_12, .color = palette->key, .max_width = ROW_NAME_WIDTH};
    text(readout, name, (Point){16, baseline}, key);
    DrawText shown = {.font = &FONT_NEODIAL_REGULAR_12, .color = palette->ink, .align = DRAW_RIGHT};
    text(readout, shown, (Point){224, baseline}, value);
    if (row < 3) {
        canvas_fill_rect(readout->canvas, (Rect){16, baseline + 9, 208, 1},
                         faded(readout, palette->faint));
    }
}

static void settings_readout(const Readout *readout)
{
    const HomeSettings *settings = &readout->view->settings;
    label(readout, "SETTINGS");
    settings_row(readout, 0, "Bluetooth", settings->bluetooth);
    settings_row(readout, 1, "Equalizer", settings->equalizer);
    settings_row(readout, 2, "Sleep timer", settings->sleep_timer);
    settings_row(readout, 3, "Battery", settings->battery);
}

static void utilities_readout(const Readout *readout)
{
    const HomeSettings *settings = &readout->view->settings;
    label(readout, "UTILITIES");
    settings_row(readout, 0, "Alarm", settings->alarm);
    settings_row(readout, 1, "Sleep sounds", settings->sounds);
    settings_row(readout, 2, "Sleep timer", settings->sleep_timer);
}

static void library_row(const Readout *readout, int row, const char *key, uint32_t count)
{
    char value[16];
    StringBuilder builder = string_builder_make(value, sizeof value);
    string_builder_append_unsigned(&builder, count);
    settings_row(readout, row, key, value);
}

static void library_readout(const Readout *readout)
{
    const LibraryTotals *totals = &readout->view->library;
    label(readout, "LIBRARY");
    library_row(readout, 0, "Songs", totals->songs);
    library_row(readout, 1, "Artists", totals->artists);
    library_row(readout, 2, "Albums", totals->albums);
    library_row(readout, 3, "Playlists", totals->playlists);
}

static void playlists_readout(const Readout *readout)
{
    uint32_t count = readout->view->library.playlists;
    char line[40];
    StringBuilder builder = string_builder_make(line, sizeof line);
    string_builder_append(&builder, "PLAYLISTS \xC2\xB7 ");
    string_builder_append_unsigned(&builder, count);
    label(readout, line);
    for (int row = 0; row < HOME_PLAYLIST_ROWS && (uint32_t)row < count; row++) {
        const HomePlaylist *playlist = &readout->view->playlists[row];
        library_row(readout, row, playlist->name, playlist->songs);
    }
    if (count > HOME_PLAYLIST_ROWS) {
        builder = string_builder_make(line, sizeof line);
        string_builder_append(&builder, "PLUS ");
        string_builder_append_unsigned(&builder, count - HOME_PLAYLIST_ROWS);
        string_builder_append(&builder, " MORE");
        DrawText note = {.font = &FONT_NEODIAL_REGULAR_11, .color = readout->view->palette->mute};
        text(readout, note, (Point){16, 180}, line);
    }
}

static void radio_band(const Readout *readout, const HomeRadio *radio, int nearest)
{
    const Palette *palette = readout->view->palette;
    canvas_fill_rect(readout->canvas, (Rect){16, RADIO_BAND_Y, 208, 1},
                     faded(readout, palette->ink));
    int32_t centre = radio->position / BAND_ONE;
    for (int step = -RADIO_REACH; step <= RADIO_REACH; step++) {
        bool major = (centre + step) % 5 == 0;
        int height = major ? 10 : 5;
        Color color = faded(readout, major ? palette->ink : palette->mute);
        canvas_fill_rect(readout->canvas,
                         (Rect){120 + step * RADIO_PIXELS, RADIO_BAND_Y - height, 1, height},
                         color);
    }
    DrawText name = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    for (int index = 0; index < radio->band.count; index++) {
        int32_t away = band_station_position(index) - centre * BAND_ONE;
        int x = 120 + (int)(away * RADIO_PIXELS / BAND_ONE);
        if (index != nearest && x > 30 && x < 210) {
            const Station *station = &radio->band.stations->list[radio->band.list[index]];
            text(readout, name, (Point){x, RADIO_BAND_Y + 16}, station->name);
        }
    }
    canvas_fill_rect(readout->canvas, (Rect){119, RADIO_BAND_Y - 18, 3, 24},
                     faded(readout, palette->acc));
}

static void radio_readout(const Readout *readout)
{
    const HomeRadio *radio = &readout->view->radio;
    const Palette *palette = readout->view->palette;
    if (radio->band.count == 0) {
        label(readout, "RADIO");
        DrawText note = {.font = &FONT_NEODIAL_REGULAR_12, .color = palette->mute};
        text(readout, note, (Point){16, 90}, "A station needs an hour of music");
        return;
    }
    label(readout, radio->on_air ? "RADIO \xC2\xB7 ON AIR" : "RADIO \xC2\xB7 TUNING");
    int nearest = band_nearest(radio->position, radio->band.count).station;
    const Station *station = &radio->band.stations->list[radio->band.list[nearest]];
    DrawText title = {.font = &FONT_NEODIAL_MEDIUM_24, .color = palette->ink, .max_width = 208};
    text(readout, title, (Point){16, 80}, station->name);
    DrawText detail = {.font = &FONT_NEODIAL_REGULAR_12, .color = palette->mute, .max_width = 208};
    text(readout, detail, (Point){16, 99}, radio->song);
    radio_band(readout, radio, nearest);
}

static void spoken_heading(const Readout *readout, const char *name, uint32_t count,
                           const char *what)
{
    char heading[40];
    StringBuilder builder = string_builder_make(heading, sizeof heading);
    string_builder_append(&builder, name);
    string_builder_append(&builder, " \xC2\xB7 ");
    string_builder_append_unsigned(&builder, count);
    string_builder_append(&builder, what);
    label(readout, heading);
}

static void spoken_text(const Readout *readout, const HomeSpoken *spoken, int x)
{
    const Palette *palette = readout->view->palette;
    DrawText title = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->ink, .max_width = 224 - x};
    text(readout, title, (Point){x, 80}, spoken->title);
    DrawText detail = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->acc, .max_width = 224 - x};
    text(readout, detail, (Point){x, 97}, spoken->detail);
}

static void books_readout(const Readout *readout)
{
    const HomeSpoken *books = &readout->view->books;
    if (books->in_progress > 0) {
        spoken_heading(readout, "BOOKS", books->in_progress, " IN PROGRESS");
    } else {
        spoken_heading(readout, "BOOKS", books->count, books->count == 1 ? " BOOK" : " BOOKS");
    }
    Color spine = faded(readout, books->color);
    canvas_fill_rect(readout->canvas, (Rect){16, 58, 44, 60}, spine);
    canvas_fill_rect(readout->canvas, (Rect){16, 72, 44, 6},
                     faded(readout, draw_fade(books->color, 0xFFFF, 64)));
    spoken_text(readout, books, 72);
}

static void podcasts_readout(const Readout *readout)
{
    const HomeSpoken *podcasts = &readout->view->podcasts;
    spoken_heading(readout, "PODCASTS", podcasts->count, podcasts->count == 1 ? " SHOW" : " SHOWS");
    canvas_fill_rect(readout->canvas, (Rect){16, 58, 48, 48}, faded(readout, podcasts->color));
    draw_disc(readout->canvas, (Point){40, 82}, 24,
              faded(readout, draw_fade(podcasts->color, 0xFFFF, 64)));
    spoken_text(readout, podcasts, 76);
}

static void draw_readout(const Readout *readout, HomeSource source)
{
    switch (source) {
    case HOME_PLAYING:
        playing_readout(readout);
        return;
    case HOME_UTILITIES:
        utilities_readout(readout);
        return;
    case HOME_SETTINGS:
        settings_readout(readout);
        return;
    case HOME_LIBRARY:
        library_readout(readout);
        return;
    case HOME_PLAYLISTS:
        playlists_readout(readout);
        return;
    case HOME_RADIO:
        radio_readout(readout);
        return;
    case HOME_BOOKS:
        books_readout(readout);
        return;
    case HOME_PODCASTS:
        podcasts_readout(readout);
        return;
    case HOME_SOURCE_COUNT:
        return;
    }
}

void home_view_draw(Canvas *canvas, const Home *home, const HomeView *view, uint32_t now_ms)
{
    const Palette *palette = view->palette;
    canvas_clear(canvas, palette->bg);
    Rect whole = {0, 0, canvas->bounds.width, READOUT_BOTTOM};
    Canvas sliding = canvas_shifted(canvas, home_readout_shift(home, now_ms), whole);
    Readout readout = {canvas, &sliding, view, home_readout_alpha(home, now_ms)};
    draw_readout(&readout, home->readout);
    chrome_clock_status(canvas, palette, view->clock, view->battery_percent);
    home_dial_draw(canvas, home, palette);
}

void home_view_draw_rising(Canvas *canvas, const Home *home, const Palette *palette, int32_t risen)
{
    int left = (int)((int64_t)(MOTION_ONE - risen) * DIAL_TRAVEL / MOTION_ONE);
    Canvas lowered = *canvas;
    lowered.bounds.y -= left;
    lowered.clip.y -= left;
    home_dial_draw(&lowered, home, palette);
}
