#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "neodial/palette.h"

enum {
    PREFS_VERSION = 1,
    PREFS_BYTES = 32,
    PREFS_SOUNDS_TIMER = 3,
    PREFS_SOUNDS_TIMERS = 7
};

#define PREFS_NO_STATION UINT32_C(0xFFFFFFFF)

extern const char PREFS_PATH[];

typedef enum NowView {
    NOW_VIEW_THEME,
    NOW_VIEW_COVER,
    NOW_VIEW_SPECTRUM,
    NOW_VIEW_COUNT
} NowView;

typedef enum LockScreen {
    LOCK_SCREEN_COVER,
    LOCK_SCREEN_SPECTRUM,
    LOCK_SCREEN_OFF,
    LOCK_SCREEN_COUNT
} LockScreen;

typedef struct Prefs {
    PaletteKind palette;
    NowView now_view;
    LockScreen lock_screen;

    bool reduce_motion;
    bool hide_battery_percent;
    bool twelve_hour;
    bool hide_books;
    bool stay_paused;
    uint8_t sounds_timer;
    uint32_t station_id;
    int32_t needle;
} Prefs;

Prefs prefs_defaults(void);
void prefs_encode(const Prefs *prefs, uint8_t *bytes);
bool prefs_decode(const uint8_t *bytes, uint32_t length, Prefs *prefs);
Prefs prefs_load(void);
bool prefs_save(const Prefs *prefs);
bool prefs_spectrum(const Prefs *prefs, const Palette *palette);
