#include "app/app.h"

#include <stddef.h>

#include "app/startup.h"
#include "core/i18n.h"
#include "core/low_battery.h"
#include "core/resident.h"
#include "core/string_builder.h"
#include "dsp/click.h"
#include "engine/card_files.h"
#include "engine/clock_store.h"
#include "engine/cover_cache.h"
#include "engine/equalizer_store.h"
#include "engine/library_rescan.h"
#include "engine/library_store.h"
#include "engine/listen_history.h"
#include "engine/listen_stats.h"
#include "engine/music_check.h"
#include "engine/player.h"
#include "engine/settings_store.h"
#include "engine/spoken_store.h"
#include "gfx/frame_diff.h"
#include "gfx/strip_renderer.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/language.h"
#include "hal/power.h"
#include "hal/storage.h"
#include "hal/system.h"
#include "hal/time.h"
#include "neodial/alarm.h"
#include "neodial/alarm_panel.h"
#include "neodial/awake.h"
#include "neodial/block_view.h"
#include "neodial/bt_log.h"
#include "neodial/bt_menu.h"
#include "neodial/catalog.h"
#include "neodial/chrome.h"
#include "neodial/clock_setup.h"
#include "neodial/cover.h"
#include "neodial/dac_keys.h"
#include "neodial/draw.h"
#include "neodial/glide.h"
#include "neodial/history_facts.h"
#include "neodial/home.h"
#include "neodial/home_view.h"
#include "neodial/input.h"
#include "neodial/library_menu.h"
#include "neodial/lock_view.h"
#include "neodial/motion.h"
#include "neodial/now_playing.h"
#include "neodial/palette.h"
#include "neodial/panels.h"
#include "neodial/prefs.h"
#include "neodial/row_list.h"
#include "neodial/setup.h"
#include "neodial/song_favorites.h"
#include "neodial/sounder.h"
#include "neodial/spoken_lists.h"
#include "neodial/station_editor.h"
#include "neodial/station_player.h"
#include "neodial/tuner.h"
#include "neodial/unlock.h"
#include "neodial/window.h"
#include "radio/band.h"
#include "radio/station_file.h"

enum {
    SCREEN_WIDTH = HAL_DISPLAY_SHORT_SIDE,
    SCREEN_HEIGHT = HAL_DISPLAY_LONG_SIDE,
    EASE_ONE = 1024,
    INTRO_HOLD_MS = BLOCK_INTRO_MS,
    INTRO_OUT_MS = INTRO_HOLD_MS + 140,
    INTRO_MS = INTRO_OUT_MS + 220,
    STRIP_HEIGHT = 32,
    SEND_ROWS = 4,
    SCREEN_ON_CLOCK_MHZ = 200,
    IDLE_CLOCK_MHZ = 96,
    INFO_REFRESH_MS = 500,
    STACK_DEPTH = 14,
    LIBRARY_FAST_STEPS = 4,
    LIBRARY_LETTER_MS = 700,
    RADIO_SLOT = 10,
    QUEUE_COUNT_MOST = 99,
    VOLUME_FAST_STEPS = 3,
    WINDOW_STALE = -1000,
    STATIC_WHILE_TUNING = BAND_STATIC_MOST / 3,
    MOVING_LISTS = 15,
    MARKER_MS = 900,
    HOME_REST_MS = 5000,
    MARKER_FADE_MS = 300,
    NO_ALBUM = -1,
    HUSH_MS = 1000,
    OFF_AGAIN_MS = 5000,
    EMPTY_NOTICE_MS = 2000,
    CHARGED_PERCENT = 95,
    CHARGE_LIT_MS = 5000,
    CABLE_GONE_MS = 1000,
    VERY_LOW_PERCENT = 5,
    LOW_AGAIN_PERCENT = 13,
    LOW_TOAST_MS = 3000,
    TOAST_BYTES = 96,
    PAGE_LISTS = 2,
    CLOCK_PAGE = 0,
    THEMES_PAGE = 1
};

typedef enum ScreenKind {
    SCREEN_HOME,
    SCREEN_LIBRARY_EVEN,
    SCREEN_LIBRARY_ODD,
    SCREEN_NOW_PLAYING,
    SCREEN_RADIO,
    SCREEN_SETTINGS,
    SCREEN_SETTINGS_GROUP,
    SCREEN_STATIONS,
    SCREEN_STATION_ACTIONS,
    SCREEN_ADD_STATION,
    SCREEN_PICK_STATION,
    SCREEN_BOOKS,
    SCREEN_PODCASTS,
    SCREEN_EPISODES,
    SCREEN_BLUETOOTH,
    SCREEN_BLUETOOTH_DEVICE,
    SCREEN_BLUETOOTH_PAIR,
    SCREEN_CLOCK,
    SCREEN_THEMES,
    SCREEN_PANEL_EVEN,
    SCREEN_PANEL_ODD,
    SCREEN_LOCK
} ScreenKind;

typedef struct ToastNote {
    char text[TOAST_BYTES];
    uint32_t until_ms;
} ToastNote;

typedef enum HoldUse {
    HOLD_SKIPS,
    HOLD_QUEUES,
    HOLD_LISTS
} HoldUse;

typedef struct SideHold {
    bool active;
    int direction;
    HoldUse use;
    uint16_t song;
    uint32_t started_ms;
    const char *text;
} SideHold;

typedef struct UsbChoice {
    RowList list;
    const StringId *options;
    int count;
    int current;
    int result;
    char label[ROW_TEXT_BYTES];
} UsbChoice;

typedef struct NeoDialApp {
    const Palette *palette;
    Input input;
    DacPress dac_pending;
    Home home;
    HomeView view;
    ScreenKind stack[STACK_DEPTH];
    int depth;
    ScreenKind leaving;
    HomeSource opened;
    LibraryMenu library_menu;
    RowList library_rows[2];
    int library_shown[2];
    int library_track;
    char library_letter;
    uint32_t library_letter_until_ms;
    NowPlaying now_playing;
    PlayQueueCursor window_cursors[NOW_PLAYING_WINDOW];
    int16_t window_up_next[NOW_PLAYING_WINDOW];
    StationAhead ahead[DIAL_STATION_AHEAD];
    int around_track;
    int window_centre;
    int left_offset;
    uint16_t left_track;
    int queue_earlier;
    int queue_later;
    bool now_favourite;
    SongFavorites songs;
    char context[CATALOG_TEXT_BYTES + 16];
    char format[24];
    char skip_note[CATALOG_TEXT_BYTES + 16];
    uint32_t volume_turn_until_ms;
    uint8_t volume_before;
    SideHold hold;
    Unlock unlock;
    int full_album;
    CoverCache covers;
    uint32_t albums_done;
    uint32_t albums_total;
    Stations stations;
    int band[STATIONS_MOST];
    int band_count;
    Tuner tuner;
    TunerSong song;
    uint32_t song_started_ms;
    StationCursor preview;
    StationPlayer radio;
    uint32_t stations_done;
    uint32_t stations_total;
    char sleep_text[24];
    Prefs prefs;
    SleepTimer sleep;
    Sounder sounder;
    Alarm alarm;
    char alarm_text[24];
    uint32_t off_until_ms;
    SounderLevel level;
    uint32_t hush_until_ms;
    SpokenStore spoken;
    bool books_present;
    bool podcasts_present;
    RowList settings_list;
    RowList group_list;
    SetupGroup settings_group;
    uint32_t marker_until_ms;
    RowList page_lists[PAGE_LISTS];
    Panels panels;
    Meter meter;
    ClockSetup clock_setup;
    char clock_text[ROW_VALUE_BYTES];
    UsbChoice choice;
    StationEditor editor;
    RowList books_list;
    RowList shows_list;
    RowList episodes_list;
    SpokenList books;
    SpokenList shows;
    SpokenList episodes;
    bool summaries_stale;
    bool intro;
    uint32_t intro_started_ms;
    Slide slide;
    bool opened_by_rest;
    uint32_t rest_since_ms;
    ToastNote toast;
    uint32_t volume_until_ms;
    uint32_t now_ms;
    uint32_t last_frame_ms;
    Awake awake;
    BluetoothLink bluetooth;
    BtMenu bt_menu;
    RowList bt_list;
    RowList bt_device_list;
    RowList bt_pair_list;
    bool bt_browsing;
    uint32_t bt_drawn_ms;
    bool dimmed;
    bool usb_power;
    bool cable_seen;
    bool charge_shown;
    bool charged;
    bool off_on_cable;
    bool cable_start;
    uint32_t off_lit_ms;
    uint32_t cable_ms;
    int low_warned;
    LowBattery low_battery;
    bool battery_empty;
    bool going_off;
    uint32_t going_off_since_ms;
    uint32_t info_refreshed_ms;
    bool display_on;
    bool lit;
    bool reduce_motion;
    Glide glide;
    int look_hour;
    bool dirty;
    bool rescan_wanted;
    bool music_check_wanted;
    uint32_t scanned_tracks;
    SettingsStore settings;
    ClockStore clock;
    ListenHistory history;
    uint32_t static_level;
    EqualizerStore equalizer;
    LibraryStore library;
    Player player;
    FrameStats frame_stats;
} NeoDialApp;

static NeoDialApp app;
static StationTotals station_totals;
static bool stations_stale;
static Color strip_pixels[SCREEN_WIDTH * STRIP_HEIGHT];
static uint32_t row_hashes[SCREEN_HEIGHT];
static FrameDiff frame_diff;

static void start_up(void);
static void show_loading(int loaded);
static void show_farewell(const char *caption);
static void go_back(void);
static void open_panel(PanelKind kind);

ECHO_STARTUP_ENTRY const AppStartup APP_STARTUP = {
    .magic = APP_STARTUP_MAGIC, .start = start_up, .read_equalizer = equalizer_store_read_file};

const AppStartup *app_startup_borrow(void)
{
    window_follow(NULL);
    const AppStartup *startup = hal_system_load_startup();
    if (startup != NULL && startup->magic == APP_STARTUP_MAGIC) {
        return startup;
    }
    hal_system_release_startup();
    return NULL;
}

void app_startup_return(void)
{
    hal_system_release_startup();
}

static bool run_start_up(void)
{
    const AppStartup *startup = hal_system_load_extras() ? app_startup_borrow() : NULL;
    if (startup == NULL) {
        app.depth = 1;
        return false;
    }
    startup->start();
    app_startup_return();
    return true;
}

static PlayerStatus playback(void)
{
    return player_status(&app.player);
}

static bool has_track(void)
{
    return playback().has_track;
}

static const Library *library(void)
{
    return &app.library.library;
}

static Color album_color(int album)
{
    return cover_placeholder_color((uint32_t)album * 2654435761u);
}

static ScreenKind top(void)
{
    return app.stack[app.depth - 1];
}

static bool alarm_active(void)
{
    return app.alarm.state != ALARM_WAITING;
}

static bool ringing(void)
{
    return app.alarm.state == ALARM_RINGING;
}

static bool sounding(void)
{
    return app.sounder.sound != SOUNDER_NONE;
}

static bool in_library(void)
{
    return top() == SCREEN_LIBRARY_EVEN || top() == SCREEN_LIBRARY_ODD;
}

static void copy_text(char *buffer, size_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

static void show_toast(const char *text)
{
    copy_text(app.toast.text, sizeof app.toast.text, text);
    app.toast.until_ms = app.now_ms + CHROME_TOAST_MS;
}

static bool books_shown(void)
{
    return app.books_present && !app.prefs.hide_books;
}

static void refresh_sources(void)
{
    home_set_sources(&app.home, home_sources(has_track(), app.view.library.playlists > 0,
                                             books_shown(), app.podcasts_present));
}

static const char *codec_name(HalAudioCodec codec)
{
    static const char *const NAMES[] = {"",    "FLAC", "MP3", "WAV",   "ALAC",
                                        "AAC", "OPUS", "QOA", "VORBIS"};
    return (size_t)codec < sizeof NAMES / sizeof NAMES[0] ? NAMES[codec] : "";
}

static void describe_format(HalAudioFormat format, char *buffer, size_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, codec_name(format.codec));
    if (format.bits_per_sample != 0 && format.sample_rate != 0) {
        string_builder_append_char(&builder, ' ');
        string_builder_append_unsigned(&builder, format.bits_per_sample);
        string_builder_append_char(&builder, '/');
        string_builder_append_unsigned(&builder, format.sample_rate / 1000);
        uint32_t tenths = format.sample_rate % 1000 / 100;
        if (tenths != 0) {
            string_builder_append_char(&builder, '.');
            string_builder_append_unsigned(&builder, tenths);
        }
    }
}

static void refresh_playing(void)
{
    PlayerStatus status = playback();
    HomePlaying *playing = &app.view.playing;
    playing->playing = status.state == PLAYER_PLAYING;
    playing->position_ms = status.position_ms;
    playing->duration_ms = status.duration_ms;
    describe_format(status.format, app.format, sizeof app.format);
    CatalogTrack track;
    if (!status.has_track || !catalog_track(library(), status.track, &track)) {
        return;
    }
    StringBuilder title = string_builder_make(playing->title, sizeof playing->title);
    string_builder_append(&title, track.title);
    catalog_join(playing->detail, sizeof playing->detail, track.artist, track.album_title);
}

static void refresh_library_totals(void)
{
    app.view.library = library_menu_totals(library());
    for (int row = 0; row < HOME_PLAYLIST_ROWS; row++) {
        HomePlaylist *playlist = &app.view.playlists[row];
        LibraryGroup group;
        uint16_t index;
        if (catalog_index_at(library(), browse_root_query(BROWSE_PLAYLISTS), (uint32_t)row,
                             &index) &&
            library_read_group(library(), LIBRARY_PLAYLISTS, index, &group)) {
            catalog_string(library(), group.name, playlist->name, sizeof playlist->name);
            playlist->songs = group.link_count;
        }
    }
}

static bool time_now(WallCivil *civil)
{
    *civil = (WallCivil){.year = CLOCK_SETUP_UNSET_YEAR, .month = 1, .day = 1};
    return clock_store_now(&app.clock, hal_clock_milliseconds(), civil);
}

static void refresh_clock_and_battery(void)
{
    WallCivil civil;
    bool set = time_now(&civil);
    bool twelve_hour = app.prefs.twelve_hour;
    StringBuilder clock = string_builder_make(app.view.clock, sizeof app.view.clock);
    if (set) {
        clock_setup_time_text(&clock, civil.hour, civil.minute, twelve_hour);
    } else {
        string_builder_append(&clock, "--:--");
    }
    clock_setup_summary(set ? &civil : NULL, twelve_hour, app.clock_text, sizeof app.clock_text);
    HalBattery battery = hal_power_battery();
    app.usb_power = battery.usb_power;
    app.view.battery_percent = battery.known ? battery.percent : -1;
    app.charged = battery.usb_power && !battery.charging && battery.known &&
                  battery.percent >= CHARGED_PERCENT;
    LowBatteryReading reading = {
        .known = battery.known, .millivolts = battery.millivolts, .usb_power = battery.usb_power};
    app.battery_empty = low_battery_update(&app.low_battery, reading, hal_clock_milliseconds());
    StringBuilder level =
        string_builder_make(app.view.settings.battery, sizeof app.view.settings.battery);
    if (battery.known) {
        string_builder_append_unsigned(&level, battery.percent);
        string_builder_append_char(&level, '%');
    } else {
        string_builder_append(&level, "\xE2\x80\x94");
    }
}

static bool on_panel(ScreenKind screen)
{
    return screen == SCREEN_PANEL_EVEN || screen == SCREEN_PANEL_ODD;
}

static RowList *panel_list(ScreenKind screen)
{
    return &app.page_lists[screen == SCREEN_PANEL_ODD ? 1 : 0];
}

static void refresh_settings(void)
{
    row_list_refresh(&app.settings_list);
    row_list_refresh(&app.group_list);
    if (on_panel(top())) {
        row_list_refresh(panel_list(top()));
    }
}

static void refresh_view(void)
{
    app.info_refreshed_ms = app.now_ms;
    app.view.palette = app.palette;
    app.view.settings.bluetooth = bluetooth_link_summary(&app.bluetooth);
    app.view.settings.equalizer = setup_equalizer_name(&app.equalizer);
    setup_sleep_text(&app.sleep, app.now_ms, app.sleep_text, sizeof app.sleep_text);
    app.view.settings.sleep_timer = app.sleep_text;
    app.view.settings.sounds =
        sounder_name(sounder_is_tone(app.sounder.sound) ? SOUNDER_NONE : app.sounder.sound);
    alarm_panel_summary(&app.alarm, app.prefs.twelve_hour, app.alarm_text, sizeof app.alarm_text);
    app.view.settings.alarm = app.alarm_text;
    refresh_playing();
    refresh_clock_and_battery();
    refresh_sources();
    refresh_settings();
}

static void rise_with_playing(void)
{
    ScreenKind from = app.leaving;
    ScreenKind to = top();
    if (app.home.selected == HOME_PLAYING && ((from == SCREEN_HOME && to == SCREEN_NOW_PLAYING) ||
                                              (from == SCREEN_NOW_PLAYING && to == SCREEN_HOME))) {
        slide_rise(&app.slide);
    }
}

static void push(ScreenKind screen)
{
    if (app.depth >= STACK_DEPTH) {
        return;
    }
    app.leaving = top();
    app.marker_until_ms = app.now_ms;
    app.stack[app.depth++] = screen;
    slide_start(&app.slide, 1, app.now_ms, app.reduce_motion);
}

static void open_now_playing(void)
{
    now_playing_open(&app.now_playing);
    app.around_track = -1;
    push(SCREEN_NOW_PLAYING);
    app.opened_by_rest = false;
    rise_with_playing();
}

static ScreenKind screen_of(HomeSource source)
{
    switch (source) {
    case HOME_LIBRARY:
        return SCREEN_LIBRARY_EVEN;
    case HOME_PLAYLISTS:
        return SCREEN_LIBRARY_ODD;
    case HOME_PLAYING:
        return SCREEN_NOW_PLAYING;
    case HOME_RADIO:
        return SCREEN_RADIO;
    case HOME_BOOKS:
        return SCREEN_BOOKS;
    case HOME_PODCASTS:
        return SCREEN_PODCASTS;
    case HOME_UTILITIES:
        return SCREEN_PANEL_EVEN;
    case HOME_SETTINGS:
        return SCREEN_SETTINGS;
    case HOME_SOURCE_COUNT:
        break;
    }
    return SCREEN_HOME;
}

static int band_index_of(int station)
{
    for (int index = 0; index < app.band_count; index++) {
        if (app.band[index] == station) {
            return index;
        }
    }
    return TUNER_NO_STATION;
}

static int band_target(void)
{
    return app.band_count > 0 ? band_nearest(app.tuner.target, app.band_count).station
                              : TUNER_NO_STATION;
}

static void settle_radio(void)
{
    app.tuner.shown = app.tuner.target;
    app.tuner.resting = TUNER_NO_STATION;
    app.tuner.locked = app.radio.active ? band_index_of(app.radio.station) : TUNER_NO_STATION;
}

static void open_radio(void)
{
    settle_radio();
    push(SCREEN_RADIO);
}

static void leave_radio(void)
{
    up_next_clear(&app.player.up_next);
    station_player_leave(&app.radio);
}

static void radio_context(void)
{
    if (!app.radio.active) {
        return;
    }
    StringBuilder context = string_builder_make(app.context, sizeof app.context);
    chrome_append_upper(&context, app.stations.list[app.radio.station].name);
    string_builder_append(&context, app.radio.live ? " \xC2\xB7 LIVE" : " \xC2\xB7 TIME-SHIFTED");
}

static void time_shift(void)
{
    if (app.radio.active && app.radio.live) {
        app.radio.live = false;
        radio_context();
    }
}

static RadioClock radio_time(void)
{
    return radio_clock_now(&app.clock.clock, hal_clock_milliseconds());
}

static void tune_in(int band_index)
{
    app.tuner.locked = band_index;
    if (!station_player_tune(&app.radio, &app.player, &app.stations, app.band[band_index],
                             radio_time())) {
        show_toast("Can't play this station");
        return;
    }
    radio_context();
    app.around_track = -1;
}

static void play_if_paused(void)
{
    if (playback().state == PLAYER_PAUSED) {
        player_toggle_pause(&app.player);
    }
}

static void radio_ok(void)
{
    if (tuner_snap(&app.tuner, app.now_ms)) {
        return;
    }
    int station = band_target();
    if (station == TUNER_NO_STATION) {
        return;
    }
    if (app.tuner.locked != station || !app.radio.active) {
        tune_in(station);
    }
    if (app.radio.active) {
        play_if_paused();
        open_now_playing();
    }
}

static void follow_static(void)
{
    uint32_t level = 0;
    uint32_t music = CLICK_LEVEL_ONE;
    if (app.display_on && top() == SCREEN_RADIO && app.band_count > 0) {
        uint32_t clarity = tuner_clarity(&app.tuner);
        uint32_t gain = band_static_gain(clarity);
        music = band_station_gain(clarity) * CLICK_LEVEL_ONE / BAND_STATION_MOST;
        bool waiting = !app.radio.active || app.tuner.locked != band_target();
        if (gain == 0 && waiting) {
            gain = STATIC_WHILE_TUNING;
        }
        level = gain * CLICK_LEVEL_ONE / BAND_ONE;
    }
    if (level == 0) {
        music = CLICK_LEVEL_ONE;
    }
    if (level != 0 || app.static_level != 0) {
        hal_audio_static(level, music);
    }
    app.static_level = level;
}

static void follow_radio(void)
{
    if (app.display_on && top() == SCREEN_RADIO) {
        if (app.tuner.locked != TUNER_NO_STATION &&
            tuner_target_clarity(&app.tuner) < TUNER_STATIC) {
            app.tuner.locked = TUNER_NO_STATION;
            follow_static();
            if (app.radio.active && playback().state == PLAYER_PLAYING) {
                player_toggle_pause(&app.player);
            }
        }
        int ready = tuner_ready(&app.tuner, app.now_ms);
        if (ready != TUNER_NO_STATION) {
            tune_in(ready);
            app.dirty = true;
        }
    }
    station_player_follow(&app.radio, &app.player, &app.stations);
}

static void pop_screen(void)
{
    if (app.depth <= 1) {
        return;
    }
    app.leaving = top();
    app.marker_until_ms = app.now_ms;
    app.depth--;
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
}

static Setup setup_context(void)
{
    return (Setup){.settings = &app.settings,
                   .equalizer = &app.equalizer,
                   .prefs = &app.prefs,
                   .stations = &app.stations,
                   .sleep = &app.sleep,
                   .bluetooth = bluetooth_link_summary(&app.bluetooth),
                   .clock = app.clock_text,
                   .battery_percent = app.view.battery_percent,
                   .now_ms = app.now_ms,
                   .group = app.settings_group};
}

static int current_hour(void)
{
    WallCivil civil;
    return time_now(&civil) ? civil.hour : -1;
}

static void apply_look(void)
{
    app.look_hour = current_hour();
    app.palette = palette_of(palette_for_hour(app.prefs.palette, app.look_hour));
    app.reduce_motion = app.prefs.reduce_motion;
    app.view.palette = app.palette;
}

static void open_stations(void)
{
    station_editor_open(&app.editor);
    push(SCREEN_STATIONS);
}

static bool bluetooth_on_top(void)
{
    return top() == SCREEN_BLUETOOTH || top() == SCREEN_BLUETOOTH_DEVICE ||
           top() == SCREEN_BLUETOOTH_PAIR;
}

static void fit_bluetooth_list(void)
{
    PointerList *list = &app.bt_list.list;
    list->selected = bt_menu_rebuild(&app.bt_menu, list->selected);
    list->count = app.bt_menu.count;
    row_list_refresh(&app.bt_list);
    row_list_refresh(&app.bt_device_list);
}

static void fit_pair_list(void)
{
    PointerList *list = &app.bt_pair_list.list;
    list->selected = bt_pair_rebuild(&app.bt_menu, list->selected, app.now_ms);
    list->count = app.bt_menu.pair_count;
    row_list_refresh(&app.bt_pair_list);
}

static void show_pair_list(void)
{
    bt_pair_open(&app.bt_menu, app.now_ms);
    row_list_open(&app.bt_pair_list, app.bt_menu.pair_count, 1, true);
}

static void follow_pairing(void)
{
    bool on_top = top() == SCREEN_BLUETOOTH_PAIR;
    if (!on_top && app.bt_menu.pair_open) {
        bt_pair_close(&app.bt_menu, app.now_ms);
    } else if (on_top && !app.bt_menu.pair_open) {
        show_pair_list();
    } else if (on_top && bt_pair_done(&app.bt_menu)) {
        bt_pair_close(&app.bt_menu, app.now_ms);
        bt_menu_build(&app.bt_menu, &app.bluetooth, hal_bluetooth_status());
        row_list_open(&app.bt_list, app.bt_menu.count, 2, true);
        pop_screen();
        app.dirty = true;
    }
}

static void open_bluetooth(void)
{
    bt_menu_build(&app.bt_menu, &app.bluetooth, hal_bluetooth_status());
    row_list_open(&app.bt_list, app.bt_menu.count, 1, true);
    bluetooth_link_browse(&app.bluetooth, true, app.now_ms);
    app.bt_browsing = true;
    app.bt_drawn_ms = app.now_ms;
    push(SCREEN_BLUETOOTH);
}

static void show_volume(void)
{
    app.volume_turn_until_ms = app.now_ms + DIAL_VOLUME_MS;
    if (!app.display_on) {
        return;
    }
    if (top() == SCREEN_NOW_PLAYING) {
        dial_show_volume(&app.now_playing.dial, playback().volume, app.now_ms);
    } else {
        app.volume_until_ms = app.now_ms + CHROME_VOLUME_MS;
    }
}

static void step_bluetooth(void)
{
    uint8_t volume = app.player.volume;
    app.bluetooth.toast_text[0] = '\0';
    app.bluetooth.sounding = sounding();
    app.bluetooth.sound_stopped = false;
    app.bluetooth.keep_open = app.static_level != 0;
    bluetooth_link_step(&app.bluetooth, &app.player, app.now_ms);
    bt_log_step(&app.player, app.now_ms);
    if (app.player.volume != volume) {
        show_volume();
        app.dirty = true;
    }
    if (app.bluetooth.sound_stopped) {
        (void)sounder_toggle(&app.sounder, &app.player);
    }
    if (app.bluetooth.toast_text[0] != '\0') {
        show_toast(app.bluetooth.toast_text);
        app.dirty = true;
    }
    follow_pairing();
    if (!bluetooth_on_top()) {
        if (app.bt_browsing) {
            bluetooth_link_browse(&app.bluetooth, false, app.now_ms);
            app.bt_browsing = false;
        }
        return;
    }
    if (!app.bt_browsing) {
        bluetooth_link_browse(&app.bluetooth, true, app.now_ms);
        app.bt_browsing = true;
    }
    if (app.now_ms - app.bt_drawn_ms >= BT_MENU_REDRAW_MS) {
        app.bt_drawn_ms = app.now_ms;
        fit_bluetooth_list();
        if (top() == SCREEN_BLUETOOTH_PAIR) {
            fit_pair_list();
        }
        app.dirty = true;
    }
}

static void bluetooth_ok(void)
{
    switch (bt_menu_press(&app.bt_menu, app.bt_list.list.selected, app.now_ms)) {
    case BT_PRESS_BACK:
        pop_screen();
        return;
    case BT_PRESS_OPEN_DEVICE:
        row_list_open(&app.bt_device_list, BT_DEVICE_ROWS, 1, true);
        push(SCREEN_BLUETOOTH_DEVICE);
        return;
    case BT_PRESS_OPEN_PAIR:
        show_pair_list();
        push(SCREEN_BLUETOOTH_PAIR);
        return;
    case BT_PRESS_STAY:
        break;
    }
    fit_bluetooth_list();
    app.dirty = true;
}

static void bluetooth_device_ok(void)
{
    if (bt_device_press(&app.bt_menu, app.bt_device_list.list.selected, app.now_ms) ==
        BT_PRESS_BACK) {
        fit_bluetooth_list();
        pop_screen();
    }
}

static void bluetooth_pair_ok(void)
{
    if (bt_pair_press(&app.bt_menu, app.bt_pair_list.list.selected, app.now_ms) == BT_PRESS_BACK) {
        fit_bluetooth_list();
        pop_screen();
        return;
    }
    fit_pair_list();
    app.dirty = true;
}

static void load_clock_setup(void)
{
    WallCivil civil;
    (void)time_now(&civil);
    clock_setup_load(&app.clock_setup, &civil);
    app.clock_setup.twelve_hour = app.prefs.twelve_hour;
}

static void clock_ok(void)
{
    ClockSetup *setup = &app.clock_setup;
    int selected = app.page_lists[CLOCK_PAGE].list.selected;
    if (selected == 0) {
        pop_screen();
        return;
    }
    setup->field = selected - 1;
    setup->editing = !setup->editing;
    if (!setup->editing) {
        int value = setup->values[setup->field];
        WallCivil civil;
        (void)time_now(&civil);
        clock_setup_load(setup, &civil);
        setup->values[setup->field] = value;
        clock_setup_turn(setup, 0);
        clock_setup_store(setup, &civil);
        if (setup->field == CLOCK_MINUTE) {
            civil.second = 0;
        }
        Settings *settings = &app.settings.settings;
        if (!clock_store_set(&app.clock, settings, &civil, settings->options[OPTION_TIME_ZONE],
                             app.now_ms)) {
            show_toast("Set until you turn it off");
        }
        app.song.valid = false;
        refresh_clock_and_battery();
        if (app.page_lists[CLOCK_PAGE].list.selected < CLOCK_SETUP_ROWS - 1) {
            row_list_turn(&app.page_lists[CLOCK_PAGE], 1);
        }
    }
    row_list_refresh(&app.page_lists[CLOCK_PAGE]);
}

static void preview_theme(void)
{
    PaletteKind kind = (PaletteKind)app.page_lists[THEMES_PAGE].list.selected;
    app.palette = palette_of(palette_for_hour(kind, current_hour()));
    app.view.palette = app.palette;
}

static void themes_ok(void)
{
    app.prefs.palette = (PaletteKind)app.page_lists[THEMES_PAGE].list.selected;
    (void)prefs_save(&app.prefs);
    apply_look();
    pop_screen();
    refresh_settings();
}

static bool theme_row(void *context, int index, ListRow *row)
{
    (void)context;
    copy_text(row->title, sizeof row->title, palette_name((PaletteKind)index));
    copy_text(row->value, sizeof row->value, (int)app.prefs.palette == index ? "In use" : "");
    return true;
}

static void press_setting(int item)
{
    Setup setup = setup_context();
    switch (setup_press(&setup, item)) {
    case SETUP_OPEN_STATIONS:
        open_stations();
        break;
    case SETUP_OPEN_CLOCK:
        app.clock_setup.editing = false;
        row_list_open(&app.page_lists[CLOCK_PAGE], CLOCK_SETUP_ROWS, 1, true);
        push(SCREEN_CLOCK);
        break;
    case SETUP_OPEN_THEMES:
        row_list_open(&app.page_lists[THEMES_PAGE], PALETTE_COUNT, (int)app.prefs.palette, true);
        push(SCREEN_THEMES);
        break;
    case SETUP_OPEN_EQUALIZER:
        equalizer_files_scan(&app.panels.equalizer_files);
        open_panel(PANEL_EQUALIZER);
        break;
    case SETUP_OPEN_BLUETOOTH:
        open_bluetooth();
        break;
    case SETUP_RESCAN_NOW:
        app.rescan_wanted = true;
        break;
    case SETUP_LOOK_CHANGED:
        apply_look();
        break;
    case SETUP_CHANGED:
    case SETUP_NOTHING:
        break;
    }
    refresh_clock_and_battery();
    refresh_settings();
}

static void settings_ok(void)
{
    int row = app.settings_list.list.selected;
    if (row == SETUP_MENU_BLUETOOTH) {
        press_setting(SETUP_BLUETOOTH);
        return;
    }
    app.settings_group = (SetupGroup)(row - SETUP_MENU_FIRST_GROUP);
    row_list_open(&app.group_list, setup_group_rows(app.settings_group), 1, true);
    push(SCREEN_SETTINGS_GROUP);
}

static void settings_group_ok(void)
{
    int item = setup_group_item(app.settings_group, app.group_list.list.selected);
    if (item == SETUP_ROW_COUNT) {
        pop_screen();
        return;
    }
    press_setting(item);
}

static bool editor_screen(ScreenKind screen, EditorPage *page)
{
    static const ScreenKind SCREENS[] = {SCREEN_STATIONS, SCREEN_STATION_ACTIONS,
                                         SCREEN_ADD_STATION, SCREEN_PICK_STATION};
    for (int index = 0; index < (int)(sizeof SCREENS / sizeof SCREENS[0]); index++) {
        if (SCREENS[index] == screen) {
            *page = (EditorPage)index;
            return true;
        }
    }
    return false;
}

static ScreenKind editor_page_screen(EditorPage page)
{
    switch (page) {
    case EDITOR_LIST:
        return SCREEN_STATIONS;
    case EDITOR_ACTIONS:
        return SCREEN_STATION_ACTIONS;
    case EDITOR_KINDS:
        return SCREEN_ADD_STATION;
    case EDITOR_PICK:
        return SCREEN_PICK_STATION;
    }
    return SCREEN_STATIONS;
}

static int station_with_id(uint32_t id)
{
    for (int index = 0; index < app.stations.count; index++) {
        if (app.stations.list[index].id == id) {
            return index;
        }
    }
    return -1;
}

typedef struct BandMarks {
    bool radio;
    uint32_t radio_id;
    uint32_t needle_id;
    int needle_at;
} BandMarks;

static BandMarks band_marks(void)
{
    int target = band_target();
    BandMarks marks = {.radio = app.radio.active, .needle_at = target};
    marks.radio_id = app.radio.active ? app.stations.list[app.radio.station].id : 0;
    marks.needle_id = target != TUNER_NO_STATION ? app.stations.list[app.band[target]].id : 0;
    return marks;
}

static void rebuild_band(BandMarks marks)
{
    if (marks.radio) {
        int station = station_with_id(marks.radio_id);
        if (station < 0) {
            leave_radio();
        } else {
            app.radio.station = station;
            app.radio.cursor.station = station;
        }
    }
    app.preview = (StationCursor){.station = -1};
    app.band_count = stations_visible(&app.stations, app.band);
    int at = band_index_of(station_with_id(marks.needle_id));
    if (at == TUNER_NO_STATION) {
        at = marks.needle_at < 0 ? 0 : marks.needle_at;
        at = at >= app.band_count ? app.band_count - 1 : at;
    }
    tuner_open(&app.tuner, app.band_count, at < 0 ? 0 : at);
    app.tuner.locked = app.radio.active ? band_index_of(app.radio.station) : TUNER_NO_STATION;
    app.song.valid = false;
}

static void pop_to(ScreenKind screen)
{
    app.leaving = top();
    while (app.depth > 1 && top() != screen) {
        app.depth--;
    }
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
}

static void editor_ok(EditorPage page)
{
    BandMarks marks = band_marks();
    EditorOutcome result = station_editor_ok(&app.editor, page);
    if (result.band_changed) {
        rebuild_band(marks);
    }
    if (result.toast != NULL) {
        show_toast(result.toast);
    }
    switch (result.step) {
    case EDITOR_STAY:
        break;
    case EDITOR_BACK:
        pop_screen();
        break;
    case EDITOR_PUSH:
        push(editor_page_screen(result.page));
        break;
    case EDITOR_TO_LIST:
        pop_to(SCREEN_STATIONS);
        break;
    }
    row_list_refresh(station_editor_rows(&app.editor, page));
    row_list_refresh(station_editor_rows(&app.editor, EDITOR_LIST));
}

static void editor_turn(EditorPage page, int direction)
{
    BandMarks marks = band_marks();
    if (station_editor_turn(&app.editor, page, direction)) {
        rebuild_band(marks);
    }
}

static void drop_moving_station(void)
{
    if (app.editor.moving >= 0 && hal_system_load_extras() && !station_editor_drop(&app.editor)) {
        show_toast("Couldn't save that");
    }
}

static bool spoken_row(void *context, int index, ListRow *row)
{
    return spoken_list_row(context, library(), &app.spoken, index, row);
}

static void play_spoken(const SpokenList *list, const RowList *rows, const char *kind,
                        const char *name)
{
    if (!app.radio.active &&
        spoken_list_playing(list, library(), &app.player, rows->list.selected)) {
        if (playback().state == PLAYER_PAUSED) {
            player_toggle_pause(&app.player);
        }
        open_now_playing();
        return;
    }
    leave_radio();
    if (!spoken_list_play(list, library(), &app.spoken, &app.player, rows->list.selected)) {
        show_toast("Can't play this");
        return;
    }
    StringBuilder context = string_builder_make(app.context, sizeof app.context);
    string_builder_append(&context, kind);
    string_builder_append(&context, " \xC2\xB7 ");
    string_builder_append(&context, name);
    spoken_upper(app.context);
    app.summaries_stale = true;
    open_now_playing();
}

static const char *selected_title(const RowList *rows)
{
    int slot = rows->list.selected - rows->window_first;
    return slot >= 0 && slot < ROW_LIST_WINDOW && rows->rows[slot].valid ? rows->rows[slot].title
                                                                         : "";
}

static void books_ok(void)
{
    play_spoken(&app.books, &app.books_list, "BOOK", selected_title(&app.books_list));
}

static void shows_ok(void)
{
    BrowseItem item;
    if (!spoken_list_item(&app.shows, library(), app.shows_list.list.selected, &item)) {
        return;
    }
    if (item.kind != BROWSE_ITEM_FOLDER) {
        play_spoken(&app.shows, &app.shows_list, "PODCAST", selected_title(&app.shows_list));
        return;
    }
    if (!spoken_list_open(&app.episodes, library(), &app.shows, app.shows_list.list.selected)) {
        show_toast("No episodes yet");
        return;
    }
    row_list_open(&app.episodes_list, (int)app.episodes.count, 0, false);
    push(SCREEN_EPISODES);
}

static void episodes_ok(void)
{
    play_spoken(&app.episodes, &app.episodes_list, "PODCAST", app.episodes.title);
}

static int library_buffer(ScreenKind screen)
{
    return screen == SCREEN_LIBRARY_ODD ? 1 : 0;
}

static void show_library_level(int level)
{
    int buffer = level % 2;
    const LibraryLevel *shown = &app.library_menu.levels[level];
    row_list_open(&app.library_rows[buffer], shown->count, shown->selected, false);
    app.library_rows[buffer].steady = true;
    app.library_shown[buffer] = level;
}

static const LibraryLevel *library_level_of(ScreenKind screen)
{
    return &app.library_menu.levels[app.library_shown[library_buffer(screen)]];
}

static bool library_row(void *context, int index, ListRow *row)
{
    return library_menu_row(context, library(), index, app.library_track, row);
}

static void prepare_library(int buffer)
{
    int playing = has_track() ? (int)playback().track : LIBRARY_MENU_NO_TRACK;
    if (playing != app.library_track) {
        app.library_track = playing;
        row_list_refresh(&app.library_rows[0]);
        row_list_refresh(&app.library_rows[1]);
    }
    row_list_prepare(&app.library_rows[buffer], library_row,
                     &app.library_menu.levels[app.library_shown[buffer]]);
}

static bool playing_from(BrowseQuery source)
{
    BrowseQuery current = app.player.queue.plan.source;
    return playback().state != PLAYER_IDLE && !app.radio.active && current.kind == source.kind &&
           current.group == source.group && current.subject == source.subject &&
           current.artist == source.artist;
}

static bool play_list(PlayerListStart start)
{
    ShuffleMode before = app.player.shuffle;
    leave_radio();
    start.in_order = !start.shuffled;
    app.player.shuffle = start.shuffled ? SHUFFLE_SONGS : SHUFFLE_OFF;
    if (!player_play_from(&app.player, start)) {
        app.player.shuffle = before;
        show_toast("Can't play this");
        return false;
    }
    return true;
}

static void play_from_library(LibraryPick pick)
{
    if (has_track() && playback().track == pick.track && playing_from(pick.source)) {
        open_now_playing();
        return;
    }
    PlayerListStart start = {
        .source = pick.source, .position = pick.position, .seed = app.now_ms, .in_order = true};
    if (!app.radio.active && player_keep_playing(&app.player, start)) {
        app.player.shuffle = SHUFFLE_OFF;
    } else if (!play_list(start)) {
        return;
    }
    library_menu_context(library_menu_top(&app.library_menu), app.context, sizeof app.context);
    open_now_playing();
}

static void shuffle_from_library(LibraryPick pick)
{
    uint32_t seed = hal_clock_microseconds();
    if (!play_list((PlayerListStart){.source = pick.source,
                                     .position = seed % pick.songs,
                                     .seed = seed,
                                     .shuffled = true})) {
        return;
    }
    library_menu_context(library_menu_top(&app.library_menu), app.context, sizeof app.context);
    open_now_playing();
}

static void open_books(void)
{
    if (!spoken_list_shelf(&app.books, library(), SPOKEN_AUDIOBOOK)) {
        show_toast("No books on the card");
        return;
    }
    row_list_open(&app.books_list, (int)app.books.count, 0, false);
    push(SCREEN_BOOKS);
}

static PanelHost panel_host(void)
{
    WallCivil civil;
    bool clock_set = time_now(&civil);
    return (PanelHost){.panels = &app.panels,
                       .store = &app.library,
                       .player = &app.player,
                       .sounder = &app.sounder,
                       .sleep = &app.sleep,
                       .prefs = &app.prefs,
                       .alarm = &app.alarm,
                       .equalizer = &app.equalizer,
                       .now_ms = app.now_ms,
                       .now_seconds = wall_clock_seconds_of(&civil),
                       .clock_set = clock_set};
}

static ScreenKind panel_screen(int depth)
{
    return depth % 2 == 0 ? SCREEN_PANEL_EVEN : SCREEN_PANEL_ODD;
}

static void open_panel(PanelKind kind)
{
    Panels *panels = &app.panels;
    if (!on_panel(top())) {
        panels->depth = 0;
    } else {
        panels->levels[panels->depth - 1].selected = panel_list(top())->list.selected;
    }
    if (panels->depth >= PANEL_DEPTH || app.depth >= STACK_DEPTH) {
        return;
    }
    PanelHost host = panel_host();
    panels->editing = false;
    panels->levels[panels->depth].kind = kind;
    ScreenKind screen = panel_screen(panels->depth++);
    row_list_open(panel_list(screen), panel_rows(&host, kind), panel_first(&host, kind), false);
    push(screen);
}

static void open_new_playlist(void)
{
    app.panels.subject = panel_no_subject();
    open_panel(PANEL_PLAYLIST_NAME);
}

static void panel_back(void)
{
    Panels *panels = &app.panels;
    panels->editing = false;
    (void)equalizer_store_save(&app.equalizer);
    panels->depth--;
    if (panels->depth > 0) {
        const PanelLevel *level = &panels->levels[panels->depth - 1];
        PanelHost host = panel_host();
        row_list_open(panel_list(panel_screen(panels->depth - 1)), panel_rows(&host, level->kind),
                      level->selected, false);
    }
}

static void close_panels(void)
{
    pop_screen();
    app.depth -= app.panels.depth - 1;
    app.panels.depth = 0;
    refresh_library_totals();
    library_menu_recount(&app.library_menu, library());
    if (in_library()) {
        LibraryLevel *level = library_menu_top(&app.library_menu);
        level->selected = app.library_rows[library_buffer(top())].list.selected;
        if (level->makes && app.panels.last_playlist >= 0) {
            level->selected = LIBRARY_MENU_SHUFFLE_ROW + 1 + app.panels.last_playlist;
        }
        show_library_level(app.library_menu.depth - 1);
    }
}

static void panel_turn(InputAction action)
{
    RowList *rows = panel_list(top());
    PanelHost host = panel_host();
    if (panel_change(&host, app.panels.levels[app.panels.depth - 1].kind, rows->list.selected,
                     action.direction * (action.spinning ? LIBRARY_FAST_STEPS : 1))) {
        row_list_refresh(rows);
        return;
    }
    row_list_turn(rows, action.direction * (action.spinning ? LIBRARY_FAST_STEPS : 1));
}

static void panel_press(void)
{
    PanelHost host = panel_host();
    app.panels.note[0] = '\0';
    PanelAnswer answer = panel_ok(&host, app.panels.levels[app.panels.depth - 1].kind,
                                  panel_list(top())->list.selected);
    if (app.panels.note[0] != '\0') {
        show_toast(app.panels.note);
    }
    switch (answer.act) {
    case PANEL_OPEN:
        open_panel(answer.kind);
        return;
    case PANEL_LEAVE:
        go_back();
        return;
    case PANEL_CLOSE:
        close_panels();
        return;
    case PANEL_RESCAN:
        app.rescan_wanted = true;
        return;
    case PANEL_STAY:
        row_list_refresh(panel_list(top()));
        return;
    }
}

static void library_ok(void)
{
    const RowList *rows = &app.library_rows[library_buffer(top())];
    LibraryPick pick = library_menu_choose(&app.library_menu, library(), rows->list.selected);
    int level = app.library_menu.depth - 1;
    switch (pick.choice) {
    case LIBRARY_CHOICE_OPENED:
        app.library_letter_until_ms = app.now_ms;
        show_library_level(level);
        push(level % 2 == 0 ? SCREEN_LIBRARY_EVEN : SCREEN_LIBRARY_ODD);
        return;
    case LIBRARY_CHOICE_BACK:
        app.library_letter_until_ms = app.now_ms;
        show_library_level(level);
        pop_screen();
        return;
    case LIBRARY_CHOICE_EMPTY:
        show_toast("Nothing here yet");
        return;
    case LIBRARY_CHOICE_PLAY:
        play_from_library(pick);
        return;
    case LIBRARY_CHOICE_SHUFFLE:
        shuffle_from_library(pick);
        return;
    case LIBRARY_CHOICE_BOOKS:
        open_books();
        return;
    case LIBRARY_CHOICE_NEW_PLAYLIST:
        open_new_playlist();
        return;
    case LIBRARY_CHOICE_NONE:
        return;
    }
}

static void library_turn(InputAction action)
{
    PointerList *list = &app.library_rows[library_buffer(top())].list;
    const LibraryLevel *level = library_level_of(top());
    if (!action.spinning) {
        pointer_list_turn(list, action.direction);
        return;
    }
    if (!library_menu_lettered(level)) {
        pointer_list_turn(list, action.direction * LIBRARY_FAST_STEPS);
        return;
    }
    int target = library_menu_jump(level, library(), list->selected, action.direction);
    int moved = target - list->selected;
    pointer_list_turn(list, moved);
    if (moved > 1 || moved < -1) {
        pointer_list_place(list, (target - (moved > 0 ? 1 : -1)) * MOTION_ONE);
    }
    app.library_letter = library_menu_letter(level, library(), target);
    app.library_letter_until_ms = app.now_ms + LIBRARY_LETTER_MS;
}

static void open_source(HomeSource source)
{
    app.opened = source;
    ScreenKind screen = screen_of(source);
    if (screen == SCREEN_LIBRARY_EVEN) {
        library_menu_open(&app.library_menu, !app.prefs.hide_books);
        show_library_level(0);
    } else if (screen == SCREEN_LIBRARY_ODD) {
        library_menu_open(&app.library_menu, !app.prefs.hide_books);
        (void)library_menu_choose(&app.library_menu, library(), LIBRARY_ENTRY_PLAYLISTS);
        show_library_level(app.library_menu.depth - 1);
    } else if (screen == SCREEN_RADIO) {
        open_radio();
        return;
    } else if (screen == SCREEN_PANEL_EVEN) {
        open_panel(PANEL_UTILITIES);
        return;
    } else if (screen == SCREEN_SETTINGS) {
        row_list_open(&app.settings_list, SETUP_MENU_ROWS, 0, true);
    } else if (screen == SCREEN_BOOKS) {
        open_books();
        return;
    } else if (screen == SCREEN_PODCASTS) {
        if (!spoken_list_shelf(&app.shows, library(), SPOKEN_PODCAST)) {
            show_toast("No podcasts on the card");
            return;
        }
        row_list_open(&app.shows_list, (int)app.shows.count, 0, false);
    } else if (screen == SCREEN_NOW_PLAYING) {
        play_if_paused();
        open_now_playing();
        return;
    }
    push(screen);
}

static void go_home(void)
{
    if (app.depth == 1) {
        show_toast("Already home");
        return;
    }
    drop_moving_station();
    apply_look();
    app.leaving = top();
    app.depth = 1;
    dial_drop(&app.now_playing.dial);
    app.summaries_stale = true;
    home_point_at(&app.home, app.opened, app.now_ms);
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
    rise_with_playing();
    if (app.slide.rising) {
        app.home.readout_since_ms = app.now_ms - HOME_FADE_MS;
    }
}

static void library_back(void)
{
    (void)library_menu_choose(&app.library_menu, library(), LIBRARY_MENU_BACK_ROW);
    app.library_letter_until_ms = app.now_ms;
    show_library_level(app.library_menu.depth - 1);
}

static void go_back(void)
{
    if (app.depth <= 2) {
        go_home();
        return;
    }
    ScreenKind from = top();
    pop_screen();
    drop_moving_station();
    apply_look();
    dial_drop(&app.now_playing.dial);
    if (from == SCREEN_LIBRARY_EVEN || from == SCREEN_LIBRARY_ODD) {
        library_back();
    } else if (from == SCREEN_BLUETOOTH_DEVICE || from == SCREEN_BLUETOOTH_PAIR) {
        fit_bluetooth_list();
    } else if (on_panel(from)) {
        panel_back();
    }
    if (top() == SCREEN_RADIO) {
        settle_radio();
    }
    refresh_settings();
    row_list_refresh(station_editor_rows(&app.editor, EDITOR_LIST));
}

static bool single_album(void)
{
    return !app.radio.active && app.player.queue.plan.source.kind == BROWSE_ALBUM_TRACKS;
}

static DialContext dial_context(void)
{
    PlayerStatus status = playback();
    return (DialContext){.now_ms = app.now_ms,
                         .station = app.radio.active,
                         .single_album = single_album(),
                         .track = status.has_track ? status.track : -1,
                         .position_ms = status.position_ms,
                         .duration_ms = status.duration_ms,
                         .mode = dial_mode_of(status.shuffle, status.repeat),
                         .earlier = app.queue_earlier,
                         .later = app.queue_later};
}

static void play_ahead(int index)
{
    if (station_player_tune(&app.radio, &app.player, &app.stations, app.radio.station,
                            app.ahead[index].starts)) {
        app.radio.live = false;
        radio_context();
        play_if_paused();
    }
    app.around_track = -1;
}

static int window_slot(int offset)
{
    return offset - app.now_playing.centre + NOW_PLAYING_REACH;
}

static void play_queue_offset(int offset)
{
    int slot = window_slot(offset);
    if (slot < 0 || slot >= NOW_PLAYING_WINDOW || !app.now_playing.window[slot].valid) {
        return;
    }
    if (app.radio.active) {
        play_ahead(offset - 1);
        return;
    }
    int up_next = app.window_up_next[slot];
    bool started = up_next >= 0 ? player_jump_to_up_next(&app.player, (uint16_t)up_next)
                                : player_jump_to_queue(&app.player, app.window_cursors[slot]);
    if (started) {
        play_if_paused();
    }
    app.around_track = -1;
}

static void set_mode(DialMode mode)
{
    static const uint8_t SHUFFLES[DIAL_MODES] = {SHUFFLE_OFF, SHUFFLE_SONGS, SHUFFLE_ALBUMS,
                                                 SHUFFLE_OFF, SHUFFLE_OFF};
    static const uint8_t REPEATS[DIAL_MODES] = {REPEAT_OFF, REPEAT_ALL, REPEAT_ALL, REPEAT_ALL,
                                                REPEAT_ONE};
    PlayerStatus status = playback();
    if (status.shuffle != (ShuffleMode)SHUFFLES[mode]) {
        player_set_shuffle(&app.player, (ShuffleMode)SHUFFLES[mode], app.now_ms);
    }
    if (status.repeat != (RepeatMode)REPEATS[mode]) {
        player_set_repeat(&app.player, (RepeatMode)REPEATS[mode]);
    }
    app.around_track = -1;
}

static void toggle_favourite(void)
{
    PlayerStatus status = playback();
    if (!status.has_track) {
        return;
    }
    FavoriteResult result = song_favorites_toggle(&app.songs, status.track);
    static const char *const NOTES[] = {"Added to favourites", "Removed from favourites",
                                        "Favourites are full"};
    show_toast(result.saved ? NOTES[result.change] : "Can't save favourites");
    app.now_favourite = song_favorites_contains(&app.songs, status.track);
}

static bool now_spectrum(void)
{
    return prefs_spectrum(&app.prefs, app.palette);
}

static void act_on_dial(DialResult result)
{
    switch (result.effect) {
    case DIAL_NOTHING:
        return;
    case DIAL_PAUSE:
        if (playback().state == PLAYER_PLAYING) {
            time_shift();
        }
        player_toggle_pause(&app.player);
        return;
    case DIAL_SEEK:
        time_shift();
        player_seek(&app.player, result.position_ms);
        return;
    case DIAL_PLAY_NOW:
        play_queue_offset(result.queue_offset);
        app.now_playing.dial.queue_shown = 0;
        return;
    case DIAL_SET_MODE:
        set_mode(result.mode);
        return;
    case DIAL_FAVOURITE:
        toggle_favourite();
        return;
    case DIAL_VIEW:
        app.prefs.now_view = now_spectrum() ? NOW_VIEW_COVER : NOW_VIEW_SPECTRUM;
        (void)prefs_save(&app.prefs);
        return;
    case DIAL_NOT_ON_STATION:
        show_toast("A station plays in its own order");
        return;
    }
}

static void now_playing_ok(void)
{
    DialContext context = dial_context();
    act_on_dial(dial_ok(&app.now_playing.dial, &context));
}

static void change_alarm_volume(int delta)
{
    int volume = app.alarm.setting.volume + delta;
    if (volume < 1 || volume > ALARM_VOLUME_STEPS) {
        return;
    }
    app.alarm.setting.volume = (uint8_t)volume;
    StringBuilder text = string_builder_make(app.toast.text, sizeof app.toast.text);
    string_builder_append(&text, "Alarm volume ");
    string_builder_append_unsigned(&text, (uint32_t)volume * 100 / ALARM_VOLUME_STEPS);
    string_builder_append_char(&text, '%');
    app.toast.until_ms = app.now_ms + CHROME_TOAST_MS;
}

static void volume_step(int delta)
{
    if (ringing()) {
        change_alarm_volume(delta);
        return;
    }
    player_change_volume(&app.player, delta);
    show_volume();
}

static bool can_go_next(PlayerStatus status)
{
    PlayQueueCursor cursor;
    return app.radio.active || app.player.up_next.count > 0 ||
           play_queue_neighbor(&app.player.queue, 1, false, &cursor) || status.repeat == REPEAT_ALL;
}

static bool can_go_back(PlayerStatus status)
{
    PlayQueueCursor cursor;
    return !app.radio.active && status.position_ms <= PLAYER_RESTART_THRESHOLD_MS &&
           (app.player.from_up_next || play_queue_neighbor(&app.player.queue, -1, false, &cursor));
}

static const char *jump_text(int direction)
{
    return direction > 0 ? "30 s forward \xE2\x80\xBA" : "\xE2\x80\xB9 15 s back";
}

static const char *skip_text(int direction)
{
    PlayerStatus status = playback();
    if (sounding()) {
        return direction > 0 ? "Next sound \xE2\x80\xBA" : "\xE2\x80\xB9 Previous sound";
    }
    if (!status.has_track) {
        return "Nothing is playing";
    }
    if (status.spoken) {
        return jump_text(direction);
    }
    if (direction > 0) {
        return can_go_next(status) ? "Next song \xE2\x80\xBA" : "That's the last song";
    }
    return can_go_back(status) ? "\xE2\x80\xB9 Previous song" : "\xE2\x80\xB9 From the start";
}

static void note_skip(const char *what)
{
    CatalogTrack track;
    PlayerStatus status = playback();
    StringBuilder note = string_builder_make(app.skip_note, sizeof app.skip_note);
    string_builder_append(&note, what);
    if (status.has_track && catalog_track(library(), status.track, &track)) {
        string_builder_append(&note, " \xC2\xB7 ");
        string_builder_append(&note, track.title);
    }
    show_toast(app.skip_note);
}

static bool cover_slides(void)
{
    return app.display_on && !app.reduce_motion && top() == SCREEN_NOW_PLAYING && !now_spectrum() &&
           !single_album() && app.now_playing.dial.grab != DIAL_GRAB_QUEUE;
}

static void stop_cover_slide(void)
{
    app.now_playing.drift = 0;
    app.left_offset = 0;
    app.window_centre = WINDOW_STALE;
}

static void slide_to_skipped(int direction, uint16_t left)
{
    if (!cover_slides()) {
        return;
    }
    now_playing_skip(&app.now_playing, direction);
    app.left_offset = -direction;
    app.left_track = left;
}

static void follow_cover_slide(uint32_t fraction)
{
    if (!cover_slides()) {
        if (app.now_playing.drift != 0) {
            stop_cover_slide();
        }
        return;
    }
    PlayerStatus status = playback();
    bool skips = app.hold.active && status.has_track && !status.spoken;
    int direction = skips ? app.hold.direction : 0;
    bool goes = direction > 0 ? can_go_next(status) : direction < 0 && can_go_back(status);
    if (now_playing_drift(&app.now_playing, goes ? direction : 0, fraction)) {
        stop_cover_slide();
    }
}

static void jump_in_book(int direction)
{
    player_skip(&app.player, direction);
    dial_drop(&app.now_playing.dial);
    if (app.display_on && top() != SCREEN_NOW_PLAYING) {
        show_toast(jump_text(direction));
    }
}

static void skip_song(int direction)
{
    if (sounder_skip(&app.sounder, &app.player, direction)) {
        show_toast(sounder_name(app.sounder.sound));
        return;
    }
    PlayerStatus status = playback();
    if (status.has_track && status.spoken) {
        jump_in_book(direction);
        return;
    }
    if (!status.has_track || (direction > 0 && !can_go_next(status))) {
        return;
    }
    const char *what = NULL;
    if (direction > 0) {
        player_skip(&app.player, 1);
        what = "Next";
        slide_to_skipped(1, status.track);
    } else if (can_go_back(status)) {
        player_skip(&app.player, -1);
        what = "Previous";
        slide_to_skipped(-1, status.track);
    } else {
        player_seek(&app.player, 0);
    }
    time_shift();
    dial_drop(&app.now_playing.dial);
    app.around_track = -1;
    if (!app.display_on || top() == SCREEN_NOW_PLAYING) {
        return;
    }
    if (what == NULL) {
        show_toast("From the start");
    } else {
        note_skip(what);
    }
}

static void side_press(int direction)
{
    app.hold.active = false;
    app.volume_before = playback().volume;
    volume_step(direction);
}

static bool can_queue(void)
{
    return has_track() && !app.radio.active && !app.player.spoken;
}

static bool song_to_queue(uint16_t *track)
{
    if (!app.display_on || !can_queue() || !in_library()) {
        return false;
    }
    return library_menu_song(library_menu_top(&app.library_menu), library(),
                             app.library_rows[library_buffer(top())].list.selected, track);
}

static void queue_song(uint16_t track)
{
    if (player_add_to_up_next(&app.player, track) == PLAYER_UP_NEXT_FULL) {
        show_toast("The queue is full");
        return;
    }
    app.around_track = -1;
    CatalogTrack song;
    uint32_t waiting = app.player.up_next.count;
    StringBuilder note = string_builder_make(app.skip_note, sizeof app.skip_note);
    string_builder_append(&note, "Plays next");
    if (waiting > 1) {
        note = string_builder_make(app.skip_note, sizeof app.skip_note);
        string_builder_append(&note, "In the queue, ");
        string_builder_append_unsigned(&note, waiting);
    }
    if (catalog_track(library(), track, &song)) {
        string_builder_append(&note, " \xC2\xB7 ");
        string_builder_append(&note, song.title);
    }
    show_toast(app.skip_note);
}

static bool song_to_list(void)
{
    if (!app.display_on || !in_library()) {
        return false;
    }
    const LibraryLevel *level = library_menu_top(&app.library_menu);
    uint32_t position = 0;
    return library_menu_item(level, app.library_rows[library_buffer(top())].list.selected,
                             &position) &&
           panel_subject(&app.panels.subject, library(), level->query, position);
}

static const char *list_text(void)
{
    return app.panels.subject.adds ? "Add to playlist" : "Change playlist";
}

static void open_song_lists(void)
{
    open_panel(app.panels.subject.adds ? PANEL_PLAYLIST_PICK : PANEL_PLAYLIST_MENU);
}

static const char *queue_text(void)
{
    return app.player.up_next.count > 0 ? "Add to the queue" : "Play next";
}

static void side_hold_shows(int direction)
{
    uint16_t song = 0;
    HoldUse use = direction > 0 && song_to_queue(&song) ? HOLD_QUEUES
                  : direction < 0 && song_to_list()     ? HOLD_LISTS
                                                        : HOLD_SKIPS;
    player_change_volume(&app.player, (int)app.volume_before - (int)playback().volume);
    app.volume_until_ms = 0;
    app.volume_turn_until_ms = 0;
    dial_hide_volume(&app.now_playing.dial, app.now_ms);
    app.hold = (SideHold){.active = true,
                          .direction = direction,
                          .use = use,
                          .song = song,
                          .started_ms = app.now_ms,
                          .text = use == HOLD_QUEUES  ? queue_text()
                                  : use == HOLD_LISTS ? list_text()
                                                      : skip_text(direction)};
}

static bool act_on_side(InputAction action)
{
    if (ringing() && (action.kind == INPUT_SKIP || action.kind == INPUT_SKIP_SHOW)) {
        return true;
    }
    switch (action.kind) {
    case INPUT_VOLUME:
        side_press(action.direction);
        return true;
    case INPUT_SKIP_SHOW:
        side_hold_shows(action.direction);
        return true;
    case INPUT_SKIP:
        if (app.hold.active && app.hold.use == HOLD_QUEUES) {
            queue_song(app.hold.song);
        } else if (app.hold.active && app.hold.use == HOLD_LISTS) {
            open_song_lists();
        } else {
            skip_song(action.direction);
        }
        app.hold.active = false;
        return true;
    case INPUT_VOLUME_RELEASE:
        app.hold.active = false;
        return true;
    case INPUT_TURN:
    case INPUT_OK:
    case INPUT_BACK:
    case INPUT_POWER:
    case INPUT_POWER_HOLD:
        return false;
    }
    return false;
}

static bool turn_is_volume(InputAction action)
{
    if (ringing() || action.kind != INPUT_TURN ||
        (int32_t)(app.volume_turn_until_ms - app.now_ms) <= 0) {
        return false;
    }
    return !app.display_on || top() != SCREEN_NOW_PLAYING || app.now_playing.dial.grab == DIAL_FREE;
}

static void remember(void)
{
    drop_moving_station();
    app.prefs.needle = app.tuner.target;
    app.prefs.station_id =
        app.radio.active ? app.stations.list[app.radio.station].id : PREFS_NO_STATION;
    (void)prefs_save(&app.prefs);
    spoken_store_flush(&app.spoken, playback(), app.now_ms);
}

static void use_wanted_clock(void)
{
    hal_audio_allow_slow_clock(!app.display_on);
    if (!hal_audio_status().idle) {
        return;
    }
    uint32_t wanted = app.display_on ? SCREEN_ON_CLOCK_MHZ : IDLE_CLOCK_MHZ;
    if (hal_system_clock_mhz() != wanted) {
        hal_system_set_clock_mhz(wanted);
    }
}

static void set_dimmed(bool dimmed)
{
    if (app.dimmed == dimmed) {
        return;
    }
    app.dimmed = dimmed;
    hal_display_set_brightness(dimmed ? SETTINGS_BRIGHTNESS_MIN : app.settings.settings.brightness);
}

static int screen_battery(void)
{
    HalBattery battery = hal_power_battery();
    (void)chrome_set_status(!app.prefs.hide_battery_percent, battery.usb_power, CHROME_STOPPED);
    return battery.known ? battery.percent : -1;
}

static void follow_status(void)
{
    PlayerStatus status = playback();
    ChromePlay play = !status.has_track                ? CHROME_STOPPED
                      : status.state == PLAYER_PLAYING ? CHROME_PLAYING
                                                       : CHROME_PAUSED;
    if (chrome_set_status(!app.prefs.hide_battery_percent, app.usb_power, play)) {
        app.dirty = true;
    }
}

static bool lock_wanted(void)
{
    return has_track() && app.prefs.lock_screen != LOCK_SCREEN_OFF;
}

static bool lock_charge(void)
{
    if (alarm_active()) {
        return false;
    }
    if (!app.usb_power) {
        return app.charge_shown && !lock_wanted();
    }
    return app.charge_shown || playback().state != PLAYER_PLAYING;
}

static void show_first_screen(void)
{
    app.depth = 1;
    app.slide.active = false;
    app.summaries_stale = true;
    refresh_view();
    if (app.usb_power && !app.cable_seen) {
        app.cable_seen = true;
        app.charge_shown = true;
    }
    home_point_at(&app.home, home_wake_source(has_track()), app.now_ms);
    if (alarm_active() || app.charge_shown || lock_wanted()) {
        app.around_track = -1;
        app.unlock = (Unlock){.clicks = 0};
        app.stack[app.depth++] = SCREEN_LOCK;
    }
}

static void set_display(bool on)
{
    set_dimmed(false);
    app.display_on = on;
    hal_display_set_power(on);
    app.lit = on;
    use_wanted_clock();
    if (on) {
        glide_restart(&app.glide, app.now_ms);
        frame_diff_forget(&frame_diff);
        apply_look();
        show_first_screen();
    } else {
        app.charge_shown = false;
        remember();
        player_save(&app.player);
    }
    dial_drop(&app.now_playing.dial);
}

static void follow_cable(void)
{
    if (app.usb_power == app.cable_seen) {
        return;
    }
    app.dirty = true;
    if (app.usb_power && !app.display_on) {
        awake_touch(&app.awake, app.now_ms);
        set_display(true);
        return;
    }
    app.cable_seen = app.usb_power;
    if (!app.usb_power || !app.display_on) {
        return;
    }
    awake_touch(&app.awake, app.now_ms);
    if (top() == SCREEN_LOCK) {
        app.charge_shown = true;
    } else {
        show_toast("Charging");
    }
}

static bool history_on(void)
{
    return app.settings.settings.options[OPTION_LISTEN_HISTORY] == LISTEN_HISTORY_ON;
}

static void follow_history(void)
{
    PlayerStatus status = playback();
    if (history_on()) {
        listen_history_follow(&app.history, library(), &status, app.now_ms);
    } else {
        listen_history_close(&app.history, app.now_ms);
    }
}

static void save_place(void)
{
    remember();
    settings_store_capture(&app.settings, playback());
    settings_store_save(&app.settings);
    player_save(&app.player);
}

static void quiet(void)
{
    sounder_stop(&app.sounder);
    if (playback().state == PLAYER_PLAYING) {
        player_toggle_pause(&app.player);
    }
}

static void switch_off_on_cable(void)
{
    app.off_on_cable = true;
    app.going_off = false;
    app.sleep.choice = 0;
    quiet();
    listen_history_close(&app.history, app.now_ms);
    save_place();
    player_release_output(&app.player);
    bluetooth_link_sleep(&app.bluetooth);
    app.off_lit_ms = app.now_ms;
    app.cable_ms = app.now_ms;
    app.toast.until_ms = app.now_ms;
    set_dimmed(false);
    if (!app.display_on) {
        set_display(true);
    }
    app.dirty = true;
}

static void power_off(void)
{
    if (hal_power_battery().usb_power) {
        switch_off_on_cable();
        return;
    }
    frame_diff_forget(&frame_diff);
    show_farewell("Turning off");
    listen_history_close(&app.history, app.now_ms);
    save_place();
    hal_display_set_power(false);
    app.lit = false;
    hal_power_off();
}

static void say_battery_empty(void)
{
    listen_history_close(&app.history, app.now_ms);
    save_place();
    sounder_stop(&app.sounder);
    player_release_output(&app.player);
    hal_display_set_power(true);
    frame_diff_forget(&frame_diff);
    show_farewell("Battery empty");
    app.going_off = true;
    app.going_off_since_ms = app.now_ms;
}

static void wait_to_go_off(void)
{
    if (hal_power_battery().usb_power) {
        switch_off_on_cable();
    } else if (app.now_ms - app.going_off_since_ms >= EMPTY_NOTICE_MS) {
        hal_display_set_power(false);
        app.lit = false;
        hal_power_off();
    }
}

static void play_or_pause(void)
{
    if (!hal_system_load_extras() || !sounder_toggle(&app.sounder, &app.player)) {
        player_toggle_pause(&app.player);
    }
}

static uint32_t clock_seconds(bool *clock_set)
{
    WallCivil civil;
    *clock_set = time_now(&civil);
    return wall_clock_seconds_of(&civil);
}

static bool ring_with(BrowseQuery query, bool shuffled)
{
    uint32_t songs = browse_count(library(), query);
    uint32_t seed = hal_clock_microseconds();
    return songs > 0 && play_list((PlayerListStart){.source = query,
                                                    .position = shuffled ? seed % songs : 0,
                                                    .seed = seed,
                                                    .shuffled = shuffled});
}

static void ring_alarm(void)
{
    app.sleep.choice = 0;
    app.hush_until_ms = app.now_ms;
    app.toast.until_ms = app.now_ms;
    if (app.display_on) {
        remember();
        dial_drop(&app.now_playing.dial);
        set_dimmed(false);
        show_first_screen();
    } else {
        set_display(true);
    }
    app.dirty = true;
    BrowseQuery music;
    bool rings = alarm_music(&app.alarm, library(), &music) &&
                 ring_with(music, app.alarm.setting.source != ALARM_ALBUM);
    if (!rings && !sounder_play(&app.sounder, &app.player, app.alarm.setting.tone) &&
        !sounder_play(&app.sounder, &app.player, SOUND_BEEPS)) {
        (void)ring_with(browse_root_query(BROWSE_ALL_SONGS), true);
    }
}

static void snooze_alarm(void)
{
    quiet();
    alarm_snooze(&app.alarm, app.now_ms);
    app.dirty = true;
}

static void stop_alarm(void)
{
    bool clock_set;
    if (ringing()) {
        quiet();
    }
    alarm_stop(&app.alarm, clock_seconds(&clock_set));
    app.dirty = true;
}

static bool previewing(void)
{
    return on_panel(top()) && app.display_on &&
           app.panels.levels[app.panels.depth - 1].kind == PANEL_ALARM_SOUND;
}

static void follow_alarm(void)
{
    bool clock_set;
    if (!app.alarm.loaded) {
        alarm_load(&app.alarm);
    }
    uint32_t seconds = clock_seconds(&clock_set);
    switch (alarm_step(&app.alarm, clock_set, seconds, app.now_ms)) {
    case ALARM_RING:
        ring_alarm();
        return;
    case ALARM_GIVE_UP:
        stop_alarm();
        show_first_screen();
        return;
    case ALARM_NOTHING:
        break;
    }
    if (ringing() && !sounding() && playback().state == PLAYER_PAUSED) {
        snooze_alarm();
    } else if (!ringing() && sounder_is_tone(app.sounder.sound) && !previewing()) {
        sounder_stop(&app.sounder);
    }
}

static void follow_level(void)
{
    if (ringing()) {
        sounder_level(&app.level, alarm_level(&app.alarm),
                      alarm_portion(&app.alarm, app.now_ms, SOUNDER_WHOLE - 1));
        return;
    }
    bool hushed = (int32_t)(app.hush_until_ms - app.now_ms) > 0;
    uint32_t portion = hushed ? 1 : setup_sleep_portion(&app.sleep, app.now_ms, SOUNDER_WHOLE);
    sounder_level(&app.level, app.player.volume, portion);
}

static void unlock(void)
{
    app.leaving = top();
    app.depth = 1;
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
}

static void leave_lock(void)
{
    if (alarm_active()) {
        stop_alarm();
    }
    unlock();
}

static void turn_off_by_hand(void)
{
    if (ringing()) {
        stop_alarm();
        show_first_screen();
        return;
    }
    if (app.alarm.setting.on && (int32_t)(app.off_until_ms - app.now_ms) <= 0) {
        if (!app.display_on) {
            set_display(true);
        }
        app.off_until_ms = app.now_ms + OFF_AGAIN_MS;
        show_toast("No alarm when off. Hold again");
        app.toast.until_ms = app.off_until_ms;
        return;
    }
    power_off();
}

static void act_in_the_dark(InputAction action)
{
    switch (action.kind) {
    case INPUT_OK:
        play_or_pause();
        return;
    case INPUT_POWER:
        set_display(true);
        return;
    case INPUT_POWER_HOLD:
        turn_off_by_hand();
        return;
    case INPUT_TURN:
    case INPUT_BACK:
    case INPUT_VOLUME:
    case INPUT_SKIP_SHOW:
    case INPUT_SKIP:
    case INPUT_VOLUME_RELEASE:
        return;
    }
}

static bool lowering_by_itself(void)
{
    return app.slide.active && app.slide.rising && app.opened_by_rest &&
           top() == SCREEN_NOW_PLAYING;
}

static void turn(InputAction action)
{
    if (app.slide.active && app.leaving == SCREEN_LOCK) {
        return;
    }
    if (lowering_by_itself()) {
        go_home();
    }
    if (app.slide.rising && top() == SCREEN_HOME) {
        app.slide.active = false;
    }
    switch (top()) {
    case SCREEN_HOME:
        home_turn(&app.home, action.direction, action.time_ms);
        return;
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
        library_turn(action);
        return;
    case SCREEN_NOW_PLAYING: {
        DialContext context = dial_context();
        dial_turn(&app.now_playing.dial, action.direction, action.fast, &context);
        return;
    }
    case SCREEN_RADIO:
        tuner_turn(&app.tuner, action.direction, app.now_ms);
        return;
    case SCREEN_SETTINGS:
        row_list_turn(&app.settings_list, action.direction);
        return;
    case SCREEN_SETTINGS_GROUP:
        row_list_turn(&app.group_list, action.direction);
        return;
    case SCREEN_STATIONS:
        editor_turn(EDITOR_LIST, action.direction);
        return;
    case SCREEN_STATION_ACTIONS:
        editor_turn(EDITOR_ACTIONS, action.direction);
        return;
    case SCREEN_ADD_STATION:
        editor_turn(EDITOR_KINDS, action.direction);
        return;
    case SCREEN_PICK_STATION:
        editor_turn(EDITOR_PICK, action.direction);
        return;
    case SCREEN_BOOKS:
        row_list_turn(&app.books_list, action.direction);
        return;
    case SCREEN_PODCASTS:
        row_list_turn(&app.shows_list, action.direction);
        return;
    case SCREEN_EPISODES:
        row_list_turn(&app.episodes_list, action.direction);
        return;
    case SCREEN_BLUETOOTH:
        row_list_turn(&app.bt_list, action.direction);
        return;
    case SCREEN_BLUETOOTH_DEVICE:
        row_list_turn(&app.bt_device_list, action.direction);
        return;
    case SCREEN_BLUETOOTH_PAIR:
        row_list_turn(&app.bt_pair_list, action.direction);
        return;
    case SCREEN_CLOCK:
        if (app.clock_setup.editing) {
            clock_setup_turn(&app.clock_setup, action.direction);
            row_list_refresh(&app.page_lists[CLOCK_PAGE]);
        } else {
            row_list_turn(&app.page_lists[CLOCK_PAGE], action.direction);
        }
        return;
    case SCREEN_THEMES:
        row_list_turn(&app.page_lists[THEMES_PAGE], action.direction);
        preview_theme();
        return;
    case SCREEN_PANEL_EVEN:
    case SCREEN_PANEL_ODD:
        panel_turn(action);
        return;
    case SCREEN_LOCK:
        unlock_turn(&app.unlock, action.direction, app.now_ms);
        return;
    }
}

static void press_ok(void)
{
    if (lowering_by_itself()) {
        play_if_paused();
        return;
    }
    switch (top()) {
    case SCREEN_HOME:
        open_source(app.home.selected);
        return;
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
        library_ok();
        return;
    case SCREEN_NOW_PLAYING:
        now_playing_ok();
        return;
    case SCREEN_RADIO:
        radio_ok();
        return;
    case SCREEN_SETTINGS:
        settings_ok();
        return;
    case SCREEN_SETTINGS_GROUP:
        settings_group_ok();
        return;
    case SCREEN_STATIONS:
        editor_ok(EDITOR_LIST);
        return;
    case SCREEN_STATION_ACTIONS:
        editor_ok(EDITOR_ACTIONS);
        return;
    case SCREEN_ADD_STATION:
        editor_ok(EDITOR_KINDS);
        return;
    case SCREEN_PICK_STATION:
        editor_ok(EDITOR_PICK);
        return;
    case SCREEN_BOOKS:
        books_ok();
        return;
    case SCREEN_PODCASTS:
        shows_ok();
        return;
    case SCREEN_EPISODES:
        episodes_ok();
        return;
    case SCREEN_BLUETOOTH:
        bluetooth_ok();
        return;
    case SCREEN_BLUETOOTH_DEVICE:
        bluetooth_device_ok();
        return;
    case SCREEN_BLUETOOTH_PAIR:
        bluetooth_pair_ok();
        return;
    case SCREEN_CLOCK:
        clock_ok();
        return;
    case SCREEN_THEMES:
        themes_ok();
        return;
    case SCREEN_PANEL_EVEN:
    case SCREEN_PANEL_ODD:
        panel_press();
        return;
    case SCREEN_LOCK:
        if (ringing()) {
            snooze_alarm();
        } else {
            play_or_pause();
        }
        return;
    }
}

static void act_on_screen(InputAction action)
{
    switch (action.kind) {
    case INPUT_TURN:
        turn(action);
        return;
    case INPUT_OK:
        press_ok();
        return;
    case INPUT_BACK:
        if (top() == SCREEN_LOCK) {
            leave_lock();
        } else {
            go_back();
        }
        return;
    case INPUT_POWER:
        if (ringing()) {
            snooze_alarm();
        }
        set_display(false);
        return;
    case INPUT_POWER_HOLD:
        turn_off_by_hand();
        return;
    case INPUT_VOLUME:
    case INPUT_SKIP_SHOW:
    case INPUT_SKIP:
    case INPUT_VOLUME_RELEASE:
        return;
    }
}

static void take_keys(void)
{
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
        input_key(&app.input, transition);
    }
    input_update(&app.input, app.now_ms);
}

static void read_input(void)
{
    take_keys();
    InputAction action;
    while (!app.off_on_cable && input_next(&app.input, &action)) {
        awake_touch(&app.awake, app.now_ms);
        app.rest_since_ms = app.now_ms;
        set_dimmed(false);
        app.dirty = true;
        if (!hal_system_load_extras()) {
            act_in_the_dark(action);
        } else if (turn_is_volume(action)) {
            volume_step(action.direction * (action.fast ? VOLUME_FAST_STEPS : 1));
        } else if (act_on_side(action)) {
            continue;
        } else if (app.display_on) {
            act_on_screen(action);
        } else {
            act_in_the_dark(action);
        }
    }
}

static NowPlayingLook now_playing_look(void)
{
    PlayerStatus status = playback();
    NowPlayingState state = {.playing = status.state == PLAYER_PLAYING,
                             .station = app.radio.active,
                             .single_album = single_album(),
                             .favourite = app.now_favourite,
                             .spectrum = now_spectrum(),
                             .mode = dial_mode_of(status.shuffle, status.repeat),
                             .earlier = app.queue_earlier,
                             .later = app.queue_later,
                             .position_ms = status.position_ms,
                             .duration_ms = status.duration_ms,
                             .context = app.context[0] != '\0' ? app.context : "NOW PLAYING",
                             .format = app.format};
    return (NowPlayingLook){
        .palette = app.palette,
        .meter = &app.meter,
        .battery_percent = app.view.battery_percent,
        .now_ms = app.now_ms,
        .glide = top() == SCREEN_NOW_PLAYING || top() == SCREEN_HOME ? app.glide.shown : 0,
        .clock = app.view.clock,
        .state = state};
}

static void count_label(char *label, size_t capacity, const char *name, uint32_t count,
                        const char *what)
{
    StringBuilder builder = string_builder_make(label, capacity);
    string_builder_append(&builder, name);
    string_builder_append(&builder, " \xC2\xB7 ");
    string_builder_append_unsigned(&builder, count);
    string_builder_append(&builder, what);
}

static const RowList *rows_of(ScreenKind screen)
{
    EditorPage page;
    if (editor_screen(screen, &page)) {
        return station_editor_rows(&app.editor, page);
    }
    switch (screen) {
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
        return &app.library_rows[library_buffer(screen)];
    case SCREEN_SETTINGS:
        return &app.settings_list;
    case SCREEN_SETTINGS_GROUP:
        return &app.group_list;
    case SCREEN_BLUETOOTH:
        return &app.bt_list;
    case SCREEN_BLUETOOTH_DEVICE:
        return &app.bt_device_list;
    case SCREEN_BLUETOOTH_PAIR:
        return &app.bt_pair_list;
    case SCREEN_CLOCK:
        return &app.page_lists[CLOCK_PAGE];
    case SCREEN_THEMES:
        return &app.page_lists[THEMES_PAGE];
    case SCREEN_PANEL_EVEN:
    case SCREEN_PANEL_ODD:
        return panel_list(screen);
    case SCREEN_BOOKS:
        return &app.books_list;
    case SCREEN_PODCASTS:
        return &app.shows_list;
    case SCREEN_EPISODES:
        return &app.episodes_list;
    default:
        return NULL;
    }
}

static void follow_glide(void)
{
    static const uint32_t PLAYING_GLIDE = 0xFFu << 24;
    const RowList *rows = rows_of(top());
    uint32_t key = (uint32_t)app.depth << 24 | (uint32_t)top() << 16;
    int travel = 0;
    if (rows != NULL && rows->list.position == rows->list.selected * MOTION_ONE) {
        key |= (uint32_t)rows->list.selected & 0xFFFFu;
        travel = row_list_hidden(rows);
    } else if (top() == SCREEN_NOW_PLAYING && app.now_playing.now.valid) {
        key = PLAYING_GLIDE | app.now_playing.now.track.index;
        travel = now_playing_hidden(&app.now_playing);
    } else if (top() == SCREEN_HOME && !home_moving(&app.home)) {
        travel = home_view_hidden(&app.home, &app.view);
        key = travel > 0 ? PLAYING_GLIDE | (uint32_t)playback().track : key;
    }
    glide_follow(&app.glide, key, app.reduce_motion ? 0 : travel, app.now_ms);
    app.view.glide = top() == SCREEN_HOME ? app.glide.shown : 0;
}

static uint8_t marker_alpha(void)
{
    int32_t left = (int32_t)(app.marker_until_ms - app.now_ms);
    if (left <= 0) {
        return 0;
    }
    return left >= MARKER_FADE_MS ? DRAW_OPAQUE : (uint8_t)(left * DRAW_OPAQUE / MARKER_FADE_MS);
}

static void follow_marker(void)
{
    const RowList *rows = rows_of(top());
    if (rows != NULL && rows->list.position != rows->list.selected * MOTION_ONE) {
        app.marker_until_ms = app.now_ms + MARKER_MS;
    }
}

static void draw_list_screen(Canvas *canvas, ScreenKind screen)
{
    char label[CATALOG_TEXT_BYTES + 16];
    RowListLook look = {.palette = app.palette,
                        .battery_percent = app.view.battery_percent,
                        .label = label,
                        .glide = screen == top() ? app.glide.shown : 0,
                        .marker = screen == top() ? marker_alpha() : 0};
    EditorPage page;
    if (screen == SCREEN_SETTINGS) {
        copy_text(label, sizeof label, "SETTINGS");
    } else if (screen == SCREEN_SETTINGS_GROUP) {
        StringBuilder name = string_builder_make(label, sizeof label);
        string_builder_append(&name, "SETTINGS \xC2\xB7 ");
        chrome_append_upper(&name, setup_group_name(app.settings_group));
    } else if (editor_screen(screen, &page)) {
        station_editor_label(&app.editor, page, label, sizeof label);
        look.hint = station_editor_hint(&app.editor, page);
    } else if (screen == SCREEN_LIBRARY_EVEN || screen == SCREEN_LIBRARY_ODD) {
        const LibraryLevel *level = library_level_of(screen);
        library_menu_label(level, label, sizeof label);
        look.letter =
            screen == top() && app.now_ms < app.library_letter_until_ms ? app.library_letter : '\0';
    } else if (screen == SCREEN_BLUETOOTH) {
        copy_text(label, sizeof label, "BLUETOOTH");
    } else if (screen == SCREEN_BLUETOOTH_DEVICE) {
        copy_text(label, sizeof label, app.bt_menu.chosen.name);
        spoken_upper(label);
    } else if (screen == SCREEN_BLUETOOTH_PAIR) {
        copy_text(label, sizeof label, "PAIR NEW DEVICE");
    } else if (screen == SCREEN_CLOCK) {
        copy_text(label, sizeof label, "TIME AND DATE");
        look.hint = clock_setup_hint(&app.clock_setup);
    } else if (screen == SCREEN_THEMES) {
        copy_text(label, sizeof label, "THEME");
        look.swatches = true;
    } else if (on_panel(screen)) {
        look.label = app.panels.labels[screen == SCREEN_PANEL_ODD ? 1 : 0];
    } else if (screen == SCREEN_BOOKS) {
        count_label(label, sizeof label, "BOOKS", app.books.count, "");
    } else if (screen == SCREEN_PODCASTS) {
        count_label(label, sizeof label, "PODCASTS", app.shows.count, " SHOWS");
    } else {
        copy_text(label, sizeof label, app.episodes.title);
        spoken_upper(label);
    }
    row_list_draw(canvas, rows_of(screen), look);
}

static bool lock_spectrum(void)
{
    return alarm_active() || app.prefs.lock_screen == LOCK_SCREEN_SPECTRUM;
}

static void draw_lock(Canvas *canvas)
{
    const NowPlayingEntry *now = &app.now_playing.now;
    char detail[2 * CATALOG_TEXT_BYTES] = "";
    if (alarm_active()) {
        alarm_panel_detail(&app.alarm, app.now_ms, detail, sizeof detail);
    } else if (now->valid) {
        catalog_join(detail, sizeof detail, now->track.artist, now->track.album_title);
    }
    LockLook look = {.palette = app.palette,
                     .heading = alarm_active()  ? "ALARM"
                                : app.charged   ? "LOCKED \xC2\xB7 CHARGED"
                                : app.usb_power ? "LOCKED \xC2\xB7 CHARGING"
                                                : "LOCKED",
                     .meter = &app.meter,
                     .clock = app.view.clock,
                     .title = alarm_active() ? "Turn the wheel to stop"
                              : now->valid   ? now->track.title
                                             : "",
                     .detail = detail,
                     .art = now->art,
                     .battery_percent = app.view.battery_percent,
                     .unlock = app.unlock.shown,
                     .spectrum = lock_spectrum(),
                     .charge = lock_charge(),
                     .charge_note = app.charged     ? "Charged"
                                    : app.usb_power ? "Charging"
                                                    : "Unplugged"};
    lock_view_draw(canvas, &look);
}

static void draw_screen(Canvas *canvas, ScreenKind screen)
{
    switch (screen) {
    case SCREEN_HOME:
        home_view_draw(canvas, &app.home, &app.view, app.now_ms);
        return;
    case SCREEN_NOW_PLAYING:
        now_playing_draw(canvas, &app.now_playing, now_playing_look());
        return;
    case SCREEN_RADIO:
        tuner_draw(canvas, &app.tuner,
                   (TunerLook){.palette = app.palette,
                               .battery_percent = app.view.battery_percent,
                               .now_ms = app.now_ms,
                               .band = {&app.stations, app.band, app.band_count},
                               .song = &app.song});
        return;
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
    case SCREEN_SETTINGS:
    case SCREEN_SETTINGS_GROUP:
    case SCREEN_STATIONS:
    case SCREEN_STATION_ACTIONS:
    case SCREEN_ADD_STATION:
    case SCREEN_PICK_STATION:
    case SCREEN_BOOKS:
    case SCREEN_PODCASTS:
    case SCREEN_EPISODES:
    case SCREEN_BLUETOOTH:
    case SCREEN_BLUETOOTH_DEVICE:
    case SCREEN_BLUETOOTH_PAIR:
    case SCREEN_CLOCK:
    case SCREEN_THEMES:
    case SCREEN_PANEL_EVEN:
    case SCREEN_PANEL_ODD:
        draw_list_screen(canvas, screen);
        return;
    case SCREEN_LOCK:
        draw_lock(canvas);
        return;
    }
}

static void draw_shifted(Canvas *canvas, ScreenKind screen, int dx)
{
    Rect whole = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
    Canvas shifted = canvas_shifted(canvas, dx, whole);
    draw_screen(&shifted, screen);
}

static void draw_rising(Canvas *canvas, int32_t risen)
{
    NowPlayingLook look = now_playing_look();
    look.home = risen;
    int seen = app.home.readout == HOME_PLAYING ? home_readout_alpha(&app.home, app.now_ms) : 0;
    look.dim = (int)(risen * (DRAW_OPAQUE - seen) / MOTION_ONE);
    now_playing_draw(canvas, &app.now_playing, look);
    home_view_draw_rising(canvas, &app.home, app.palette, risen);
}

static void draw_overlays(Canvas *canvas)
{
    if (app.hold.active) {
        uint32_t held = app.now_ms - app.hold.started_ms;
        int most = INPUT_SKIP_HOLD_MS - INPUT_SKIP_SHOW_MS;
        chrome_hold(canvas, app.palette, app.hold.text, held > (uint32_t)most ? most : (int)held,
                    most);
        return;
    }
    if (top() != SCREEN_NOW_PLAYING && app.now_ms < app.volume_until_ms) {
        chrome_volume(canvas, app.palette, playback().volume, HAL_AUDIO_VOLUME_MAX);
    }
    if (app.now_ms < app.toast.until_ms) {
        chrome_toast(canvas, app.palette, app.toast.text);
    }
}

static uint8_t intro_part(uint32_t elapsed, uint32_t from, uint32_t until)
{
    uint32_t passed = elapsed > from ? elapsed - from : 0;
    uint32_t span = until - from;
    return (uint8_t)((passed < span ? passed : span) * DRAW_OPAQUE / span);
}

static void draw_intro(Canvas *canvas, uint32_t elapsed)
{
    if (elapsed < INTRO_OUT_MS) {
        block_intro_draw(canvas, app.palette, elapsed);
        uint8_t gone = intro_part(elapsed, INTRO_HOLD_MS, INTRO_OUT_MS);
        draw_veil(canvas, app.palette->bg, gone);
    } else {
        draw_screen(canvas, SCREEN_HOME);
        uint8_t shown = intro_part(elapsed, INTRO_OUT_MS, INTRO_MS);
        draw_veil(canvas, app.palette->bg, (uint8_t)(DRAW_OPAQUE - shown));
    }
}

static void draw_frame(void *context, Canvas *canvas)
{
    (void)context;
    uint32_t intro_elapsed = app.now_ms - app.intro_started_ms;
    if (app.intro && top() == SCREEN_HOME && !app.slide.active) {
        draw_intro(canvas, intro_elapsed);
        draw_overlays(canvas);
        return;
    }
    bool rising = app.slide.rising;
    int offset = slide_offset(&app.slide, rising ? MOTION_ONE : SCREEN_WIDTH, app.now_ms);
    if (offset == 0) {
        draw_screen(canvas, top());
    } else if (rising) {
        draw_rising(canvas, top() == SCREEN_HOME ? MOTION_ONE - offset : offset);
    } else {
        int direction = app.slide.direction;
        draw_shifted(canvas, app.leaving, (offset - SCREEN_WIDTH) * direction);
        draw_shifted(canvas, top(), offset * direction);
    }
    draw_overlays(canvas);
}

static void write_strip(void *context, Rect area, const Color *pixels)
{
    (void)context;
    Rect changed;
    hal_audio_service();
    hal_bluetooth_service();
    if (!frame_diff_changed(&frame_diff, area, pixels, &changed)) {
        return;
    }
    const Color *first_row = pixels + (size_t)(changed.y - area.y) * (size_t)area.width;
    for (int sent = 0; sent < changed.height; sent += SEND_ROWS) {
        int rows = changed.height - sent < SEND_ROWS ? changed.height - sent : SEND_ROWS;
        hal_display_write(changed.x, changed.y + sent, changed.width, rows,
                          first_row + (size_t)sent * (size_t)area.width);
        hal_audio_service();
    }
}

static void render_with(FrameDrawer drawer)
{
    StripRenderer renderer = {
        .strip_pixels = strip_pixels,
        .screen_width = SCREEN_WIDTH,
        .screen_height = SCREEN_HEIGHT,
        .strip_height = STRIP_HEIGHT,
        .background = app.palette->bg,
        .drawer_paints_everything = true,
    };
    strip_renderer_render(&renderer, drawer, (FrameSink){.write = write_strip, .context = NULL});
    if (!app.lit) {
        app.lit = true;
        hal_display_set_power(true);
    }
}

static void render(void)
{
    render_with((FrameDrawer){.draw = draw_frame, .context = NULL});
}

static PointerList *moving_list(int index)
{
    static PointerList *const LISTS[MOVING_LISTS] = {&app.library_rows[0].list,
                                                     &app.library_rows[1].list,
                                                     &app.settings_list.list,
                                                     &app.editor.list.list,
                                                     &app.editor.menu.list,
                                                     &app.editor.pick.list,
                                                     &app.books_list.list,
                                                     &app.shows_list.list,
                                                     &app.episodes_list.list,
                                                     &app.bt_list.list,
                                                     &app.bt_device_list.list,
                                                     &app.bt_pair_list.list,
                                                     &app.page_lists[CLOCK_PAGE].list,
                                                     &app.page_lists[THEMES_PAGE].list,
                                                     &app.group_list.list};
    return LISTS[index];
}

static bool animating(void)
{
    bool lists_moving = false;
    for (int index = 0; index < MOVING_LISTS; index++) {
        const PointerList *list = moving_list(index);
        lists_moving = lists_moving || list->position != list->selected * MOTION_ONE;
    }
    return app.intro || app.slide.active || home_moving(&app.home) || lists_moving ||
           dial_animating(&app.now_playing.dial, app.now_ms) || app.now_playing.drift != 0 ||
           app.hold.active || (top() == SCREEN_LOCK && unlock_moving(&app.unlock)) ||
           (top() == SCREEN_RADIO &&
            (tuner_animating(&app.tuner) || tuner_clarity(&app.tuner) < BAND_ONE)) ||
           app.home.selected != app.home.readout || glide_due(&app.glide, app.now_ms) ||
           home_readout_alpha(&app.home, app.now_ms) < 255 ||
           app.now_ms < app.volume_until_ms + 50 || app.now_ms < app.toast.until_ms + 50 ||
           app.now_ms < app.library_letter_until_ms + 50 || app.now_ms < app.marker_until_ms + 50;
}

static CoverArt full_art(int album)
{
    CoverArt art = {.present = false, .placeholder = album_color(album)};
    if (album < 0) {
        return art;
    }
    if (app.full_album != album) {
        app.full_album = album;
        (void)cover_cache_load_full(&app.covers, (uint16_t)album);
    }
    art.present = cover_cache_full(&app.covers, (uint16_t)album, &art.image) == COVER_LOADED;
    return art;
}

static CoverArt half_art(int position, uint16_t album)
{
    CoverArt art = {.present = false, .placeholder = album_color(album)};
    if (cover_cache_half(&app.covers, position, album, &art.image) != COVER_LOADED) {
        (void)cover_cache_load_half(&app.covers, position, album);
    }
    art.present = cover_cache_half(&app.covers, position, album, &art.image) == COVER_LOADED;
    return art;
}

static bool step_queue(PlayQueueCursor from, int direction, PlayQueueCursor *next)
{
    return play_queue_step(&app.player.queue, from, direction, false, next);
}

static int count_direction(int direction)
{
    PlayQueueCursor cursor;
    int count = 0;
    bool found = play_queue_neighbor(&app.player.queue, direction, false, &cursor);
    while (found && count < QUEUE_COUNT_MOST) {
        count++;
        found = step_queue(cursor, direction, &cursor);
    }
    return count;
}

static void count_queue(void)
{
    if (app.radio.active) {
        app.queue_earlier = 0;
        app.queue_later = station_player_ahead(&app.radio, library(), &app.stations, app.ahead,
                                               DIAL_STATION_AHEAD);
        return;
    }
    int later = app.player.up_next.count + count_direction(1);
    app.queue_later = later > QUEUE_COUNT_MOST ? QUEUE_COUNT_MOST : later;
    app.queue_earlier = count_direction(-1) + (app.player.from_up_next ? 1 : 0);
}

static bool queue_entry(int offset, PlayQueueCursor *cursor, int *up_next)
{
    const UpNext *waiting = &app.player.up_next;
    *up_next = -1;
    if (offset > 0 && offset <= waiting->count) {
        *up_next = offset - 1;
        return true;
    }
    int direction = offset > 0 ? 1 : -1;
    int steps = offset > 0 ? offset - waiting->count : -offset;
    PlayQueueCursor at = app.player.queue.cursor;
    if (direction < 0 && app.player.from_up_next) {
        steps--;
    }
    if (steps > 0 && !play_queue_neighbor(&app.player.queue, direction, false, &at)) {
        return false;
    }
    for (int step = 1; step < steps; step++) {
        if (!step_queue(at, direction, &at)) {
            return false;
        }
    }
    *cursor = at;
    return true;
}

static bool track_at_offset(int offset, int slot, uint16_t *track)
{
    PlayerStatus status = playback();
    if (offset == 0) {
        *track = status.track;
        return status.has_track;
    }
    if (offset == app.left_offset) {
        *track = app.left_track;
        return true;
    }
    if (offset < -app.queue_earlier || offset > app.queue_later) {
        return false;
    }
    if (app.radio.active) {
        *track = app.ahead[offset - 1].track;
        return true;
    }
    int up_next = -1;
    PlayQueueCursor cursor = {0};
    if (!queue_entry(offset, &cursor, &up_next)) {
        return false;
    }
    app.window_up_next[slot] = (int16_t)up_next;
    app.window_cursors[slot] = cursor;
    if (up_next >= 0) {
        *track = app.player.up_next.tracks[up_next];
        return true;
    }
    return play_queue_track_at(&app.player.queue, cursor, track);
}

static void fill_window(int centre)
{
    NowPlaying *screen = &app.now_playing;
    screen->centre = centre;
    app.window_centre = centre;
    for (int slot = 0; slot < NOW_PLAYING_WINDOW; slot++) {
        int offset = centre + slot - NOW_PLAYING_REACH;
        NowPlayingEntry *entry = &screen->window[slot];
        uint16_t track = 0;
        LibraryTrack record;
        entry->valid =
            track_at_offset(offset, slot, &track) && catalog_track(library(), track, &entry->track);
        if (!entry->valid) {
            continue;
        }
        entry->number = library_read_track(library(), track, &record) ? record.number : 0;
        entry->art = offset == centre
                         ? full_art(entry->track.album)
                         : half_art(((offset % NOW_PLAYING_WINDOW) + NOW_PLAYING_WINDOW) %
                                        NOW_PLAYING_WINDOW,
                                    entry->track.album);
    }
}

static void prepare_now_playing(void)
{
    PlayerStatus status = playback();
    NowPlaying *screen = &app.now_playing;
    int current = status.has_track ? status.track : -1;
    if (current != app.around_track) {
        app.around_track = current;
        screen->now.valid =
            current >= 0 && catalog_track(library(), (uint16_t)current, &screen->now.track);
        app.now_favourite =
            screen->now.valid && song_favorites_contains(&app.songs, (uint16_t)current);
        count_queue();
        app.window_centre = WINDOW_STALE;
    }
    if (!screen->now.valid) {
        return;
    }
    DialGrab grab = screen->dial.grab;
    bool sliding = now_playing_sliding(screen, single_album());
    if ((sliding || grab == DIAL_GRAB_QUEUE) && app.window_centre != screen->dial.queue) {
        fill_window(screen->dial.queue);
    }
    if (!sliding) {
        screen->now.art = full_art(screen->now.track.album);
    }
}

static void refresh_song(int band_index)
{
    TunerSong *song = &app.song;
    if (band_index < 0 || band_index >= app.band_count) {
        song->valid = false;
        return;
    }
    if (song->valid && song->station == band_index) {
        song->offset_ms = app.now_ms - app.song_started_ms;
        if (song->offset_ms < song->duration_ms) {
            song->art = half_art(RADIO_SLOT, song->art_album);
            return;
        }
    }
    SchedulePlace place;
    CatalogTrack track;
    song->station = band_index;
    song->valid = station_cursor_at(&app.preview, library(), &app.stations, app.band[band_index],
                                    radio_time(), &place) &&
                  catalog_track(library(), place.song.track, &track);
    if (!song->valid) {
        return;
    }
    StringBuilder title = string_builder_make(song->title, sizeof song->title);
    string_builder_append(&title, track.title);
    StringBuilder artist = string_builder_make(song->artist, sizeof song->artist);
    string_builder_append(&artist, track.artist);
    song->offset_ms = place.offset_ms;
    song->duration_ms = place.song.duration_ms;
    song->art_album = track.album;
    song->track = place.song.track;
    song->art = half_art(RADIO_SLOT, track.album);
    app.song_started_ms = app.now_ms - place.offset_ms;
}

static void prepare_radio_readout(void)
{
    HomeRadio *radio = &app.view.radio;
    int station = band_target();
    radio->band = (TunerBand){&app.stations, app.band, app.band_count};
    radio->position = app.tuner.target;
    radio->on_air = tuner_target_clarity(&app.tuner) == BAND_ONE;
    refresh_song(station);
    catalog_join(radio->song, sizeof radio->song, app.song.valid ? app.song.title : "",
                 app.song.valid ? app.song.artist : "");
}

static void fill_summary(HomeSpoken *spoken, SpokenKind kind)
{
    SpokenSummary summary = spoken_list_summary(library(), &app.spoken, kind);
    spoken->present = summary.present;
    spoken->count = summary.count;
    spoken->in_progress = summary.in_progress;
    spoken->color = cover_placeholder_color(kind == SPOKEN_PODCAST ? 0x2F5D50u : 0x7A5C3Eu);
    copy_text(spoken->title, sizeof spoken->title, summary.title);
    copy_text(spoken->detail, sizeof spoken->detail, summary.detail);
}

static void prepare_summaries(void)
{
    HomeSource readout = app.home.readout;
    if (!app.summaries_stale || (readout != HOME_BOOKS && readout != HOME_PODCASTS)) {
        return;
    }
    app.summaries_stale = false;
    fill_summary(&app.view.books, SPOKEN_AUDIOBOOK);
    fill_summary(&app.view.podcasts, SPOKEN_PODCAST);
}

static void prepare_home(void)
{
    prepare_summaries();
    if (app.home.readout == HOME_RADIO) {
        prepare_radio_readout();
    }
    PlayerStatus status = playback();
    CatalogTrack track;
    if (status.has_track && catalog_track(library(), status.track, &track)) {
        app.view.playing.art = full_art(track.album);
    }
}

static void prepare_panel(ScreenKind screen)
{
    int buffer = screen == SCREEN_PANEL_ODD ? 1 : 0;
    int depth = app.panels.depth - 1;
    PanelHost host = panel_host();
    if (depth < 0 || depth % 2 != buffer) {
        return;
    }
    PanelView view = {.host = &host, .kind = app.panels.levels[depth].kind};
    panel_label(&host, view.kind, app.panels.labels[buffer], PANEL_LABEL_BYTES);
    row_list_prepare(&app.page_lists[buffer], panel_row, &view);
}

static void prepare_screen(ScreenKind screen)
{
    switch (screen) {
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
        prepare_library(library_buffer(screen));
        return;
    case SCREEN_NOW_PLAYING:
    case SCREEN_LOCK:
        prepare_now_playing();
        return;
    case SCREEN_HOME:
        prepare_home();
        return;
    case SCREEN_RADIO:
        refresh_song(tuner_nearest(&app.tuner));
        return;
    case SCREEN_SETTINGS: {
        Setup setup = setup_context();
        row_list_prepare(&app.settings_list, setup_menu_row, &setup);
        return;
    }
    case SCREEN_SETTINGS_GROUP: {
        Setup setup = setup_context();
        row_list_prepare(&app.group_list, setup_group_row, &setup);
        return;
    }
    case SCREEN_STATIONS:
        station_editor_prepare(&app.editor, EDITOR_LIST);
        return;
    case SCREEN_STATION_ACTIONS:
        station_editor_prepare(&app.editor, EDITOR_ACTIONS);
        return;
    case SCREEN_ADD_STATION:
        station_editor_prepare(&app.editor, EDITOR_KINDS);
        return;
    case SCREEN_PICK_STATION:
        station_editor_prepare(&app.editor, EDITOR_PICK);
        return;
    case SCREEN_BOOKS:
        row_list_prepare(&app.books_list, spoken_row, &app.books);
        return;
    case SCREEN_PODCASTS:
        row_list_prepare(&app.shows_list, spoken_row, &app.shows);
        return;
    case SCREEN_EPISODES:
        row_list_prepare(&app.episodes_list, spoken_row, &app.episodes);
        return;
    case SCREEN_BLUETOOTH:
        row_list_prepare(&app.bt_list, bt_menu_row, &app.bt_menu);
        return;
    case SCREEN_BLUETOOTH_DEVICE:
        row_list_prepare(&app.bt_device_list, bt_device_row, &app.bt_menu);
        return;
    case SCREEN_BLUETOOTH_PAIR:
        row_list_prepare(&app.bt_pair_list, bt_pair_row, &app.bt_menu);
        return;
    case SCREEN_CLOCK:
        if (!app.clock_setup.editing) {
            load_clock_setup();
            row_list_refresh(&app.page_lists[CLOCK_PAGE]);
        }
        row_list_prepare(&app.page_lists[CLOCK_PAGE], clock_setup_row, &app.clock_setup);
        return;
    case SCREEN_PANEL_EVEN:
    case SCREEN_PANEL_ODD:
        prepare_panel(screen);
        return;
    case SCREEN_THEMES:
        row_list_prepare(&app.page_lists[THEMES_PAGE], theme_row, NULL);
        return;
    }
}

static void update_screens(uint32_t elapsed_ms)
{
    uint32_t fraction = motion_ease_fraction(elapsed_ms, app.reduce_motion);
    home_update(&app.home, app.now_ms, elapsed_ms, app.reduce_motion);
    if (top() == SCREEN_LOCK && unlock_update(&app.unlock, app.now_ms, fraction)) {
        leave_lock();
    }
    for (int index = 0; index < MOVING_LISTS; index++) {
        pointer_list_update(moving_list(index), fraction);
    }
    follow_marker();
    follow_cover_slide(fraction);
    DialContext context = dial_context();
    act_on_dial(dial_update(&app.now_playing.dial, &context, fraction));
    tuner_update(&app.tuner, app.now_ms, fraction);
}

static bool resting_on_playing(void)
{
    return app.display_on && top() == SCREEN_HOME && !app.slide.active && !app.intro &&
           !app.hold.active && has_track() && app.home.selected == HOME_PLAYING &&
           app.home.readout == HOME_PLAYING && !home_moving(&app.home);
}

static void follow_rest(void)
{
    if (!resting_on_playing()) {
        app.rest_since_ms = app.now_ms;
    } else if (app.now_ms - app.rest_since_ms >= HOME_REST_MS) {
        app.opened = HOME_PLAYING;
        open_now_playing();
        app.opened_by_rest = true;
        app.dirty = true;
    }
}

static void follow_awake(void)
{
    if (ringing()) {
        awake_touch(&app.awake, app.now_ms);
    }
    if (app.usb_power || app.alarm.setting.on || alarm_active() || sounding() ||
        playback().state == PLAYER_PLAYING) {
        awake_busy(&app.awake, app.now_ms);
    }
    AwakeTimes times = {.screen_ms = settings_screen_timeout_ms(&app.settings.settings),
                        .power_ms = settings_auto_off_ms(&app.settings.settings)};
    switch (awake_step(&app.awake, times, app.display_on, app.now_ms)) {
    case AWAKE_BRIGHT:
        set_dimmed(false);
        return;
    case AWAKE_DIM:
        set_dimmed(true);
        return;
    case AWAKE_SCREEN_OFF:
        set_display(false);
        return;
    case AWAKE_POWER_OFF:
        power_off();
        return;
    }
}

static void draw_scanning(void *context, Canvas *canvas)
{
    (void)context;
    char count[32];
    StringBuilder builder = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&builder, app.scanned_tracks);
    string_builder_append(&builder, " SONGS");
    chrome_progress(canvas, app.palette, "Scanning your music", count, app.view.battery_percent);
}

static void show_scan_progress(uint32_t files, uint32_t tracks)
{
    (void)files;
    app.scanned_tracks = tracks;
    render_with((FrameDrawer){.draw = draw_scanning, .context = NULL});
    hal_system_keep_alive();
}

static const char *album_step;

static void draw_album_step(void *context, Canvas *canvas)
{
    (void)context;
    char count[32];
    StringBuilder builder = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&builder, app.albums_done);
    string_builder_append(&builder, " OF ");
    string_builder_append_unsigned(&builder, app.albums_total);
    string_builder_append(&builder, " ALBUMS");
    chrome_progress(canvas, app.palette, album_step, count, app.view.battery_percent);
}

static void show_album_step(const char *title, uint32_t done, uint32_t total)
{
    album_step = title;
    app.albums_done = done;
    app.albums_total = total;
    render_with((FrameDrawer){.draw = draw_album_step, .context = NULL});
    hal_system_keep_alive();
}

static void show_cover_progress(uint32_t done, uint32_t total)
{
    show_album_step("Finding covers", done, total);
}

static void draw_building_stations(void *context, Canvas *canvas)
{
    (void)context;
    char count[32];
    StringBuilder builder = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&builder, app.stations_done);
    string_builder_append(&builder, " OF ");
    string_builder_append_unsigned(&builder, app.stations_total);
    string_builder_append(&builder, " SONGS");
    chrome_progress(canvas, app.palette, "Tuning the radio", count, app.view.battery_percent);
}

static void show_station_progress(uint32_t done, uint32_t total)
{
    app.stations_done = done;
    app.stations_total = total;
    render_with((FrameDrawer){.draw = draw_building_stations, .context = NULL});
    hal_system_keep_alive();
}

static uint32_t today(void)
{
    WallCivil civil;
    return time_now(&civil) ? wall_clock_days_from_civil(civil.year, civil.month, civil.day) : 0;
}

static void build_stations(void)
{
    static HistoryFacts history;
    uint32_t bytes = 0;
    player_release_output(&app.player);
    void *memory = hal_system_borrow_listing(&bytes);
    StationFactsSource facts = history_facts_open(&history,
                                                  (HistoryFactsPlace){.library = library(),
                                                                      .songs = &app.songs,
                                                                      .zone = app.clock.clock.zone,
                                                                      .today = today()},
                                                  memory, bytes);
    (void)station_file_build(library(), &app.stations, &station_totals, &facts,
                             show_station_progress);
}

static void ensure_stations(void)
{
    bool loaded = !stations_stale && station_file_load(library(), &app.stations);
    stations_stale = false;
    if (!loaded && library_count(library(), LIBRARY_TRACKS) > 0) {
        build_stations();
    }
    station_editor_init(&app.editor, &app.stations, library(), &station_totals,
                        show_station_progress);
    app.band_count = stations_visible(&app.stations, app.band);
    tuner_open(&app.tuner, app.band_count, 0);
    app.tuner.target = band_clamp(app.prefs.needle, app.band_count);
    for (int index = 0; index < app.band_count; index++) {
        if (app.stations.list[app.band[index]].id == app.prefs.station_id) {
            tuner_open(&app.tuner, app.band_count, index);
        }
    }
    app.tuner.shown = app.tuner.target;
    station_player_init(&app.radio);
    app.preview = (StationCursor){.station = -1};
    app.song.valid = false;
}

static void check_music(void)
{
    app.music_check_wanted = false;
    if (hal_system_restart_pending()) {
        return;
    }
    app_show_notice(i18n_text(STR_RESCAN_MUSIC_TITLE), i18n_text(STR_RESCAN_CHECKING));
    if (!music_check_unchanged() || library_count(library(), LIBRARY_TRACKS) == 0) {
        app.rescan_wanted = true;
    } else {
        music_check_note_firmware();
    }
}

static void rescan_library(void)
{
    listen_history_close(&app.history, app.now_ms);
    spoken_store_flush(&app.spoken, playback(), app.now_ms);
    sounder_stop(&app.sounder);
    player_release_output(&app.player);
    cover_cache_close(&app.covers);
    library_store_close(&app.library);
    hal_storage_retry_card();
    app.scanned_tracks = 0;
    window_follow(NULL);
    RescanOutcome outcome =
        library_rescan_run((RescanProgress){show_scan_progress, show_cover_progress});
    app.rescan_wanted = false;
    if (outcome.result == SCAN_OK) {
        music_check_remember(music_check_fingerprint());
        stations_stale = true;
    }
    if (!run_start_up()) {
        show_toast("Start-up code missing");
    } else if (outcome.result == SCAN_NO_ROOM) {
        show_toast("Card is full");
    } else if (outcome.result != SCAN_OK) {
        show_toast("Library update failed");
    }
}

ECHO_STARTUP_CODE static void attach_english(void)
{
    const uint8_t *pack;
    uint32_t size;
    if (!hal_language_pack(LANGUAGE_ENGLISH, &pack, &size) || !i18n_attach(pack, size)) {
        i18n_detach();
    }
}

ECHO_STARTUP_CODE static void start_engine(void)
{
    attach_english();
    (void)card_files_prepare(NULL);
    settings_store_load(&app.settings);
    clock_store_start(&app.clock, &app.settings.settings, hal_clock_milliseconds());
    app.history.clock = &app.clock.clock;
    app.prefs = prefs_load();
    apply_look();
    frame_diff_forget(&frame_diff);
    show_loading(0);
    equalizer_store_load(&app.equalizer);
    library_store_open(&app.library);
    show_loading(MOTION_ONE / 4);
    player_init(&app.player, &app.library.library);
    settings_store_restore_playback(&app.settings, &app.player, hal_clock_microseconds());
    player_restore(&app.player);
    up_next_clear(&app.player.up_next);
    setup_apply_hardware(&app.settings.settings);
    equalizer_store_apply(&app.equalizer);
    show_loading(MOTION_ONE / 2);
    cover_cache_open(&app.covers, &app.library.library);
    spoken_store_load(&app.spoken, &app.library.library);
    song_favorites_load(&app.songs, &app.library.library);
    player_set_resume(&app.player, spoken_store_resume(&app.spoken));
    bluetooth_link_start(&app.bluetooth, NULL, hal_clock_milliseconds());
    show_loading(3 * MOTION_ONE / 4);
}

ECHO_STARTUP_CODE static void start_up(void)
{
    uint32_t now_ms = hal_clock_milliseconds();
    app = (NeoDialApp){.palette = palette_of(PALETTE_PAPER), .now_ms = now_ms, .dirty = true};
    app.last_frame_ms = now_ms;
    awake_init(&app.awake, now_ms);
    frame_diff_init(&frame_diff, row_hashes, SCREEN_HEIGHT);
    app.display_on = true;
    app.depth = 1;
    app.stack[0] = SCREEN_HOME;
    app.full_album = NO_ALBUM;
    app.around_track = -1;
    app.window_centre = WINDOW_STALE;
    dial_init(&app.now_playing.dial);
    hal_power_confirm_start(false);
    hal_display_set_rotation(HAL_DISPLAY_PORTRAIT);
    input_init(&app.input);
    sounder_init(&app.sounder);
    app.hush_until_ms = now_ms;
    start_engine();
    uint16_t shelf_folder = 0;
    app.books_present = spoken_shelf_folder(library(), SPOKEN_AUDIOBOOK, &shelf_folder);
    app.podcasts_present = spoken_shelf_folder(library(), SPOKEN_PODCAST, &shelf_folder);
    app.summaries_stale = true;
    refresh_library_totals();
    home_init(&app.home,
              home_sources(has_track(), app.view.library.playlists > 0, books_shown(),
                           app.podcasts_present),
              home_wake_source(has_track()), now_ms);
    ensure_stations();
    refresh_view();
    app.cable_seen = app.usb_power;
    app.cable_start = hal_power_take_usb_start() && !hal_system_start_info().warm;
    show_loading(MOTION_ONE);
}

void app_start(void)
{
    if (!run_start_up()) {
        app = (NeoDialApp){.palette = palette_of(PALETTE_PAPER), .display_on = true, .depth = 1};
        hal_display_set_rotation(HAL_DISPLAY_PORTRAIT);
        show_toast("Start-up code missing");
        return;
    }
    if (library_count(&app.library.library, LIBRARY_TRACKS) == 0) {
        rescan_library();
    } else if (music_check_firmware_is_new()) {
        app.music_check_wanted = true;
    }
}

static void follow_meter(void)
{
    bool wanted = (top() == SCREEN_NOW_PLAYING && now_spectrum()) ||
                  (top() == SCREEN_LOCK && lock_spectrum() && !lock_charge());
    bool shown = app.display_on && wanted && !app.slide.active;
    if (shown &&
        meter_step(&app.meter, sounding() || playback().state == PLAYER_PLAYING, app.now_ms)) {
        app.dirty = true;
    }
}

static const char *charge_note(void)
{
    return app.charged ? "Charged" : app.usb_power ? "Charging" : "Unplugged";
}

static void draw_off_on_cable(void *context, Canvas *canvas)
{
    (void)context;
    LockLook look = {.palette = app.palette,
                     .heading = "OFF",
                     .meter = &app.meter,
                     .clock = app.view.clock,
                     .title = "",
                     .detail = "Hold Power to turn on",
                     .battery_percent = app.view.battery_percent,
                     .charge = true,
                     .charge_note = charge_note()};
    lock_view_draw(canvas, &look);
}

static void light_off_screen(void)
{
    app.off_lit_ms = app.now_ms;
    if (!app.display_on) {
        set_display(true);
    }
    app.dirty = true;
}

static void switch_on(void)
{
    app.off_on_cable = false;
    bluetooth_link_start(&app.bluetooth, NULL, app.now_ms);
    if (app.display_on) {
        show_first_screen();
    } else {
        set_display(true);
    }
    app.depth = 1;
    app.charge_shown = false;
    app.cable_seen = app.usb_power;
    app.rest_since_ms = app.now_ms;
    awake_touch(&app.awake, app.now_ms);
    app.dirty = true;
    app_show_splash();
}

static void step_off_on_cable(void)
{
    take_keys();
    InputAction action;
    while (input_next(&app.input, &action)) {
        if (action.kind == INPUT_POWER_HOLD) {
            switch_on();
            return;
        }
        light_off_screen();
    }
    if (app.now_ms - app.info_refreshed_ms > INFO_REFRESH_MS) {
        app.info_refreshed_ms = app.now_ms;
        refresh_clock_and_battery();
        app.dirty = true;
    }
    if (app.usb_power) {
        app.cable_ms = app.now_ms;
    } else if (app.now_ms - app.cable_ms >= CABLE_GONE_MS) {
        hal_display_set_power(false);
        app.lit = false;
        hal_power_off();
        return;
    }
    if (app.display_on && app.now_ms - app.off_lit_ms >= CHARGE_LIT_MS) {
        set_display(false);
    }
    if (app.display_on && app.dirty) {
        app.dirty = false;
        (void)screen_battery();
        render_with((FrameDrawer){.draw = draw_off_on_cable, .context = NULL});
    }
}

static void follow_low_battery(void)
{
    int percent = app.view.battery_percent;
    if (app.usb_power || percent >= LOW_AGAIN_PERCENT) {
        app.low_warned = 0;
        return;
    }
    int level = percent < 0 || percent > CHROME_LOW_PERCENT ? 0
                : percent > VERY_LOW_PERCENT                ? 1
                                                            : 2;
    if (level <= app.low_warned || !app.display_on || app.intro) {
        return;
    }
    app.low_warned = level;
    StringBuilder text = string_builder_make(app.toast.text, sizeof app.toast.text);
    string_builder_append(&text, "Battery low \xC2\xB7 ");
    string_builder_append_unsigned(&text, (uint32_t)percent);
    string_builder_append_char(&text, '%');
    app.toast.until_ms = app.now_ms + LOW_TOAST_MS;
    app.dirty = true;
}

void app_step(void)
{
    hal_audio_service();
    hal_bluetooth_service();
    window_follow(window_load());
    app.now_ms = hal_clock_milliseconds();
    uint32_t elapsed = app.now_ms - app.last_frame_ms;
    app.last_frame_ms = app.now_ms;
    if (app.going_off) {
        wait_to_go_off();
        return;
    }
    app.player.resumes = !app.prefs.stay_paused;
    player_update(&app.player, app.now_ms);
    if (!hal_system_load_extras()) {
        read_input();
        app_show_notice("Restart the player", "Turn it off and on again");
        return;
    }
    use_wanted_clock();
    clock_store_step(&app.clock, app.now_ms);
    if (app.cable_start) {
        app.cable_start = false;
        switch_off_on_cable();
    }
    if (app.off_on_cable) {
        step_off_on_cable();
        return;
    }
    follow_history();
    spoken_store_follow(&app.spoken, playback(), app.now_ms);
    if (setup_sleep_ended(&app.sleep, app.now_ms)) {
        if (playback().state == PLAYER_PLAYING) {
            player_toggle_pause(&app.player);
        }
        app.player.lost = PLAYER_HEADPHONES_KEPT;
        sounder_stop(&app.sounder);
        app.hush_until_ms = app.now_ms + HUSH_MS;
        show_toast("Sleep timer ended");
        app.dirty = true;
    }
    sounder_step(&app.sounder, &app.player);
    follow_alarm();
    follow_level();
    step_bluetooth();
    read_input();
    if (app.off_on_cable) {
        return;
    }
    if (app.display_on) {
        update_screens(elapsed);
    }
    follow_radio();
    follow_static();
    if (app.now_ms - app.info_refreshed_ms > INFO_REFRESH_MS) {
        if (app.prefs.palette == PALETTE_AUTO && current_hour() != app.look_hour) {
            apply_look();
        }
        refresh_view();
        app.dirty = true;
    }
    if (app.battery_empty) {
        say_battery_empty();
        return;
    }
    follow_cable();
    follow_low_battery();
    if (app.music_check_wanted && !app.intro) {
        check_music();
    }
    if (app.rescan_wanted) {
        rescan_library();
        app.dirty = true;
    }
    follow_status();
    follow_awake();
    if (app.off_on_cable) {
        return;
    }
    if (app.intro && (!app.display_on || top() != SCREEN_HOME || home_moving(&app.home) ||
                      app.now_ms - app.intro_started_ms >= INTRO_MS)) {
        app.intro = false;
        app.dirty = true;
    }
    follow_rest();
    follow_meter();
    if (app.display_on && (app.dirty || animating())) {
        app.dirty = false;
        prepare_screen(top());
        if (app.slide.active) {
            prepare_screen(app.leaving);
        }
        follow_glide();
        render();
    }
}

void app_stop(void)
{
    listen_history_close(&app.history, hal_clock_milliseconds());
    remember();
    player_save(&app.player);
}

const FrameStats *app_frame_stats(void)
{
    return &app.frame_stats;
}

const char *app_screen_title(void)
{
    return top() == SCREEN_HOME ? "Home" : home_source_name(app.opened);
}

int app_screen_depth(void)
{
    return app.depth;
}

typedef struct Notice {
    const char *title;
    const char *message;
    int battery_percent;
} Notice;

static void draw_loading(void *context, Canvas *canvas)
{
    const int *loaded = context;
    block_loading_draw(canvas, app.palette, *loaded);
}

static void show_loading(int loaded)
{
    render_with((FrameDrawer){.draw = draw_loading, .context = &loaded});
}

static void draw_farewell(void *context, Canvas *canvas)
{
    const char *const *caption = context;
    block_name_draw(canvas, app.palette, *caption);
}

static void show_farewell(const char *caption)
{
    render_with((FrameDrawer){.draw = draw_farewell, .context = &caption});
}

static void draw_update(void *context, Canvas *canvas)
{
    const Palette *palette = app.palette != NULL ? app.palette : palette_of(PALETTE_PAPER);
    block_update_draw(canvas, palette, context);
}

void app_show_update(const char *title, const char *note, int permille)
{
    UpdateLook look = {.title = title, .note = note, .permille = permille};
    render_with((FrameDrawer){.draw = draw_update, .context = &look});
    app.dirty = true;
}

static void draw_usb(void *context, Canvas *canvas)
{
    const Palette *palette = app.palette != NULL ? app.palette : palette_of(PALETTE_PAPER);
    block_usb_draw(canvas, palette, context);
}

void app_show_usb(const AppUsbLook *look)
{
    bool still = app.reduce_motion;
    UsbLook usb = {.title = look->title,
                   .note = look->note,
                   .battery_percent = screen_battery(),
                   .energy = still ? 0 : look->energy,
                   .connected = look->connected,
                   .connected_ms = still ? BLOCK_INTRO_MS : look->connected_ms,
                   .now_ms = still ? 0 : hal_clock_milliseconds()};
    render_with((FrameDrawer){.draw = draw_usb, .context = &usb});
    app.dirty = true;
}

static void draw_safe(void *context, Canvas *canvas)
{
    const Palette *palette = app.palette != NULL ? app.palette : palette_of(PALETTE_PAPER);
    block_safe_draw(canvas, palette, context);
}

void app_show_safe(const char *title, const char *note, uint32_t elapsed_ms)
{
    SafeLook safe = {.title = title,
                     .note = note,
                     .battery_percent = screen_battery(),
                     .elapsed_ms = app.reduce_motion ? BLOCK_SAFE_MS : elapsed_ms};
    render_with((FrameDrawer){.draw = draw_safe, .context = &safe});
    app.dirty = true;
}

static void draw_notice(void *context, Canvas *canvas)
{
    const Notice *notice = context;
    const Palette *palette = app.palette != NULL ? app.palette : palette_of(PALETTE_PAPER);
    chrome_notice(canvas, palette, notice->title, notice->message, notice->battery_percent);
}

void app_show_notice(const char *title, const char *message)
{
    Notice notice = {.title = title != NULL ? title : "",
                     .message = message != NULL ? message : "",
                     .battery_percent = screen_battery()};
    render_with((FrameDrawer){.draw = draw_notice, .context = &notice});
    app.dirty = true;
}

void app_wake(void)
{
    awake_touch(&app.awake, hal_clock_milliseconds());
    set_dimmed(false);
    app.dirty = true;
    app.off_lit_ms = hal_clock_milliseconds();
    if (!app.display_on) {
        set_display(true);
    }
}

void app_release_audio(void)
{
    if (history_on()) {
        listen_history_note_computer(&app.history, hal_clock_milliseconds());
    }
    app.now_ms = hal_clock_milliseconds();
    save_place();
    if (hal_system_load_extras()) {
        sounder_stop(&app.sounder);
    }
    player_release_output(&app.player);
    bluetooth_link_sleep(&app.bluetooth);
}

struct ListenHistory *app_history_to_export(void)
{
    return history_on() ? &app.history : NULL;
}

void app_remember_dac_volume(uint8_t level)
{
    app.settings.settings.dac_volume = level;
    (void)settings_store_save(&app.settings);
}

uint32_t app_dac_keys_start(void)
{
    input_init(&app.input);
    app.dac_pending = (DacPress){.key = APP_DAC_KEY_NONE, .count = 0};
    return settings_screen_timeout_ms(&app.settings.settings);
}

static DacPress next_dac_press(uint32_t now_ms)
{
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
        input_key(&app.input, transition);
    }
    input_update(&app.input, now_ms);
    InputAction action;
    while (input_next(&app.input, &action)) {
        DacPress press = dac_press_of(action);
        if (press.count > 0) {
            return press;
        }
    }
    return (DacPress){.key = APP_DAC_KEY_NONE, .count = 0};
}

AppDacKey app_dac_next_key(void)
{
    if (app.dac_pending.count == 0) {
        app.dac_pending = next_dac_press(hal_clock_milliseconds());
    }
    if (app.dac_pending.count == 0) {
        return APP_DAC_KEY_NONE;
    }
    app.dac_pending.count--;
    return app.dac_pending.key;
}

void app_dac_keys_stop(void)
{
    input_init(&app.input);
    app.dac_pending = (DacPress){.key = APP_DAC_KEY_NONE, .count = 0};
}

static bool choice_row(void *context, int index, ListRow *row)
{
    const UsbChoice *choice = context;
    copy_text(row->title, sizeof row->title, i18n_text(choice->options[index]));
    row->marked = index == choice->current;
    return true;
}

void app_choice_show(const char *title, const StringId *options, int count, int current)
{
    UsbChoice *choice = &app.choice;
    *choice = (UsbChoice){.options = options, .count = count, .current = current, .result = -1};
    copy_text(choice->label, sizeof choice->label, title);
    spoken_upper(choice->label);
    row_list_open(&choice->list, count, current, false);
    input_init(&app.input);
    app.last_frame_ms = hal_clock_milliseconds();
    awake_touch(&app.awake, app.last_frame_ms);
    set_dimmed(false);
    if (!app.display_on) {
        set_display(true);
    }
}

static void draw_choice(void *context, Canvas *canvas)
{
    const UsbChoice *choice = context;
    RowListLook look = {.palette = app.palette,
                        .battery_percent = app.view.battery_percent,
                        .label = choice->label};
    row_list_draw(canvas, &choice->list, look);
}

static void follow_choice(UsbChoice *choice, InputAction action)
{
    if (action.kind == INPUT_TURN) {
        row_list_turn(&choice->list, action.direction);
    } else if (action.kind == INPUT_OK) {
        choice->result = choice->list.list.selected;
    } else if (action.kind == INPUT_BACK) {
        choice->result = choice->current;
    }
}

int app_choice_step(void)
{
    UsbChoice *choice = &app.choice;
    app.now_ms = hal_clock_milliseconds();
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
        input_key(&app.input, transition);
    }
    input_update(&app.input, app.now_ms);
    InputAction action;
    while (choice->result < 0 && input_next(&app.input, &action)) {
        follow_choice(choice, action);
    }
    pointer_list_update(&choice->list.list,
                        motion_ease_fraction(app.now_ms - app.last_frame_ms, app.reduce_motion));
    app.last_frame_ms = app.now_ms;
    row_list_prepare(&choice->list, choice_row, choice);
    render_with((FrameDrawer){.draw = draw_choice, .context = choice});
    return choice->result;
}

void app_choice_close(void)
{
    input_init(&app.input);
    awake_touch(&app.awake, hal_clock_milliseconds());
    app.dirty = true;
}

void app_request_rescan(void)
{
    app.rescan_wanted = true;
}

void app_request_rescan_if_music_changed(void)
{
    app.music_check_wanted = true;
}

void app_show_splash(void)
{
    if (app.reduce_motion || !app.display_on || app.cable_start || app.off_on_cable) {
        return;
    }
    app.intro = true;
    app.intro_started_ms = hal_clock_milliseconds();
    app.dirty = true;
}

bool app_charging(void)
{
    return app.off_on_cable;
}

bool app_idle(void)
{
    return !app.dirty && !animating();
}
