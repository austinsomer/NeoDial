#include <string.h>

#include "app/startup.h"
#include "check.h"
#include "hal_stubs.h"
#include "neodial/panels.h"

static Panels panels;
static Player player;
static Sounder sounder;
static SleepTimer sleep_timer;
static Prefs prefs;
static Alarm alarm_clock;

const AppStartup *app_startup_borrow(void)
{
    return NULL;
}

void app_startup_return(void)
{
}

static PanelHost host(void)
{
    return (PanelHost){.panels = &panels,
                       .player = &player,
                       .sounder = &sounder,
                       .sleep = &sleep_timer,
                       .prefs = &prefs,
                       .alarm = &alarm_clock,
                       .now_ms = 1000};
}

static void begin(void)
{
    stub_audio = (StubAudio){.works = true, .jack = HAL_AUDIO_JACK_SINGLE_ENDED};
    player = (Player){.state = PLAYER_IDLE, .volume = 20};
    sleep_timer = (SleepTimer){.choice = 0};
    prefs = prefs_defaults();
    panels = (Panels){.depth = 1};
    sounder_init(&sounder);
}

static PanelAnswer press(PanelKind kind, int row)
{
    PanelHost place = host();
    panels.note[0] = '\0';
    return panel_ok(&place, kind, row);
}

static ListRow row_of(PanelKind kind, int index)
{
    PanelHost place = host();
    PanelView view = {.host = &place, .kind = kind};
    ListRow row = {.valid = false};
    CHECK(panel_row(&view, index, &row));
    return row;
}

static void a_sound_plays_until_it_is_pressed_again(void)
{
    begin();
    CHECK_EQUAL(PANEL_STAY, press(PANEL_SOUNDS, 3).act);
    CHECK(strcmp(stub_audio.path, "/.echo/sounds/waves.flac") == 0);
    CHECK_EQUAL(SOUND_WAVES, sounder.sound);
    CHECK_EQUAL(PREFS_SOUNDS_TIMER, sleep_timer.choice);
    CHECK(row_of(PANEL_SOUNDS, 3).marked);
    CHECK(strcmp(row_of(PANEL_SOUNDS, 7).value, "45 min left") == 0);
    CHECK(strcmp(row_of(PANEL_UTILITIES, 2).value, "Waves") == 0);
    (void)press(PANEL_SOUNDS, 3);
    CHECK_EQUAL(SOUNDER_NONE, sounder.sound);
    CHECK_EQUAL(HAL_AUDIO_PAUSED, stub_audio.status.state);
    CHECK_EQUAL(0, sleep_timer.choice);
}

static void changing_the_sound_keeps_the_timer(void)
{
    begin();
    (void)press(PANEL_SOUNDS, 1);
    sleep_timer.ends_ms = 777;
    (void)press(PANEL_SOUNDS, 5);
    CHECK_EQUAL(SOUND_FIRE, sounder.sound);
    CHECK_EQUAL(777, sleep_timer.ends_ms);
    (void)press(PANEL_SOUNDS, 7);
    CHECK_EQUAL(PREFS_SOUNDS_TIMER + 1, prefs.sounds_timer);
    CHECK_EQUAL(PREFS_SOUNDS_TIMER + 1, sleep_timer.choice);
}

static void a_missing_file_says_so(void)
{
    begin();
    stub_audio.works = false;
    (void)press(PANEL_SOUNDS, 1);
    CHECK(strcmp(panels.note, "That sound isn't on the card") == 0);
    CHECK_EQUAL(SOUNDER_NONE, sounder.sound);
    CHECK_EQUAL(0, sleep_timer.choice);
}

static void a_sound_loops_without_a_gap(void)
{
    begin();
    CHECK(sounder_play(&sounder, &player, SOUND_RAIN));
    uint32_t next = stub_audio.next_token;
    CHECK_EQUAL(stub_audio.status.token + 1, next);
    sounder_step(&sounder, &player);
    CHECK_EQUAL(next, stub_audio.next_token);
    stub_audio.status.token = next;
    sounder_step(&sounder, &player);
    CHECK_EQUAL(next + 1, stub_audio.next_token);
    stub_audio.status.state = HAL_AUDIO_STOPPED;
    sounder_step(&sounder, &player);
    CHECK_EQUAL(HAL_AUDIO_PLAYING, stub_audio.status.state);
    CHECK_EQUAL(SOUND_RAIN, sounder.sound);
}

static void ok_in_the_dark_stops_and_starts_it(void)
{
    begin();
    CHECK(!sounder_toggle(&sounder, &player));
    CHECK(sounder_play(&sounder, &player, SOUND_RAIN));
    CHECK(sounder_toggle(&sounder, &player));
    CHECK_EQUAL(SOUNDER_NONE, sounder.sound);
    CHECK(sounder_toggle(&sounder, &player));
    CHECK_EQUAL(SOUND_RAIN, sounder.sound);
    CHECK(sounder_skip(&sounder, &player, -1));
    CHECK_EQUAL(SOUND_BROWN_NOISE, sounder.sound);
}

static void music_and_an_unplugged_jack_end_it(void)
{
    begin();
    CHECK(sounder_play(&sounder, &player, SOUND_RAIN));
    stub_audio.jack = HAL_AUDIO_JACK_NONE;
    sounder_step(&sounder, &player);
    CHECK_EQUAL(SOUNDER_NONE, sounder.sound);
    CHECK(sounder_toggle(&sounder, &player));
    player.loaded = true;
    sounder_step(&sounder, &player);
    CHECK_EQUAL(SOUNDER_NONE, sounder.sound);
    CHECK(!sounder_toggle(&sounder, &player));
}

static void the_volume_comes_back_after_a_fade(void)
{
    begin();
    SounderLevel level = {.faded = false};
    sounder_level(&level, 20, SOUNDER_WHOLE);
    CHECK_EQUAL(0, stub_audio.volume_changes);
    sounder_level(&level, 20, 128);
    CHECK_EQUAL(10, stub_audio.volume);
    sounder_level(&level, 20, 128);
    CHECK_EQUAL(1, stub_audio.volume_changes);
    sounder_level(&level, 21, 128);
    CHECK_EQUAL(11, stub_audio.volume);
    sounder_level(&level, 21, SOUNDER_WHOLE);
    CHECK_EQUAL(21, stub_audio.volume);
    sounder_level(&level, 21, SOUNDER_WHOLE);
    CHECK_EQUAL(3, stub_audio.volume_changes);
}

int main(void)
{
    CHECK_RUN(a_sound_plays_until_it_is_pressed_again, changing_the_sound_keeps_the_timer,
              a_missing_file_says_so, a_sound_loops_without_a_gap,
              ok_in_the_dark_stops_and_starts_it, music_and_an_unplugged_jack_end_it,
              the_volume_comes_back_after_a_fade);
}
