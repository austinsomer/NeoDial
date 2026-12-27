#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/equalizer_store.h"
#include "engine/settings_store.h"
#include "neodial/prefs.h"
#include "neodial/row_list.h"
#include "radio/stations.h"

typedef enum SetupRow {
    SETUP_THEME,
    SETUP_NOW_VIEW,
    SETUP_LOCK_SCREEN,
    SETUP_STATIONS,
    SETUP_EQUALIZER,
    SETUP_LEVELLING,
    SETUP_SLEEP,
    SETUP_BLUETOOTH,
    SETUP_BATTERY,
    SETUP_BATTERY_PERCENT,
    SETUP_SCREEN_TIMEOUT,
    SETUP_AUTO_OFF,
    SETUP_USB_MODE,
    SETUP_USB_PROMPT,
    SETUP_BRIGHTNESS,
    SETUP_CLOCK,
    SETUP_HOUR_FORMAT,
    SETUP_REDUCE_MOTION,
    SETUP_BOOKS,
    SETUP_RESCAN,
    SETUP_ABOUT,
    SETUP_ROW_COUNT
} SetupRow;

typedef enum SetupGroup {
    SETUP_GROUP_DISPLAY,
    SETUP_GROUP_SOUND,
    SETUP_GROUP_POWER,
    SETUP_GROUP_SYSTEM,
    SETUP_GROUP_COUNT
} SetupGroup;

enum {
    SETUP_MENU_BLUETOOTH = 0,
    SETUP_MENU_FIRST_GROUP = 1,
    SETUP_MENU_ROWS = SETUP_MENU_FIRST_GROUP + SETUP_GROUP_COUNT
};

typedef enum SetupResult {
    SETUP_NOTHING,
    SETUP_CHANGED,
    SETUP_OPEN_STATIONS,
    SETUP_OPEN_BLUETOOTH,
    SETUP_OPEN_CLOCK,
    SETUP_OPEN_THEMES,
    SETUP_RESCAN_NOW,
    SETUP_LOOK_CHANGED
} SetupResult;

enum {
    SETUP_SLEEP_CHOICES = 4,
    SETUP_MINUTE_MS = 60000
};

typedef struct SleepTimer {
    int choice;
    uint32_t ends_ms;
} SleepTimer;

typedef struct Setup {
    SettingsStore *settings;
    EqualizerStore *equalizer;
    Prefs *prefs;
    const Stations *stations;
    SleepTimer *sleep;
    const char *bluetooth;
    const char *clock;
    int battery_percent;
    uint32_t now_ms;
    SetupGroup group;
} Setup;

bool setup_menu_row(void *context, int index, ListRow *row);
bool setup_group_row(void *context, int index, ListRow *row);
const char *setup_group_name(SetupGroup group);
int setup_group_rows(SetupGroup group);
int setup_group_item(SetupGroup group, int index);

bool setup_row(void *context, int index, ListRow *row);
SetupResult setup_press(Setup *setup, int index);
void setup_sleep_text(const SleepTimer *sleep, uint32_t now_ms, char *buffer, uint32_t capacity);
bool setup_sleep_ended(SleepTimer *sleep, uint32_t now_ms);
const char *setup_equalizer_name(const EqualizerStore *equalizer);
void setup_apply_hardware(const Settings *settings);
