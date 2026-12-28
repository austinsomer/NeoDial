#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "neodial/catalog.h"
#include "neodial/cover.h"
#include "neodial/home.h"
#include "neodial/library_menu.h"
#include "neodial/palette.h"
#include "neodial/tuner.h"

enum {
    HOME_TEXT_BYTES = 64,
    HOME_PLAYLIST_ROWS = 4
};

typedef struct HomePlaying {
    bool playing;
    char title[CATALOG_TEXT_BYTES];
    char detail[2 * CATALOG_TEXT_BYTES];
    uint32_t position_ms;
    uint32_t duration_ms;
    CoverArt art;
} HomePlaying;

typedef struct HomeRadio {
    TunerBand band;
    int32_t position;
    bool on_air;
    char song[HOME_TEXT_BYTES];
} HomeRadio;

typedef struct HomeSpoken {
    bool present;
    uint32_t count;
    uint32_t in_progress;
    Color color;
    char title[HOME_TEXT_BYTES];
    char detail[HOME_TEXT_BYTES];
} HomeSpoken;

typedef struct HomePlaylist {
    char name[HOME_TEXT_BYTES];
    uint32_t songs;
} HomePlaylist;

typedef struct HomeSettings {
    const char *bluetooth;
    const char *equalizer;
    const char *sleep_timer;
    const char *sounds;
    const char *alarm;
    char battery[16];
} HomeSettings;

typedef struct HomeView {
    const Palette *palette;
    char clock[12];
    int battery_percent;
    int glide;
    HomePlaying playing;
    LibraryTotals library;
    HomePlaylist playlists[HOME_PLAYLIST_ROWS];
    HomeRadio radio;
    HomeSpoken books;
    HomeSpoken podcasts;
    HomeSettings settings;
} HomeView;

const char *home_source_name(HomeSource source);
int home_view_hidden(const Home *home, const HomeView *view);
void home_view_draw_rising(Canvas *canvas, const Home *home, const Palette *palette, int32_t risen);
void home_view_draw(Canvas *canvas, const Home *home, const HomeView *view, uint32_t now_ms);
