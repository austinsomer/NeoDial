#include <string.h>

#include "app/startup.h"
#include "check.h"
#include "core/wall_clock.h"
#include "hal_stubs.h"
#include "neodial/panels.h"

enum {
    MINUTE = 60,
    HOUR = 60 * MINUTE,
    DAY = 24 * HOUR
};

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

static uint32_t at(int day, int hour, int minute)
{
    WallCivil civil = {.year = 2026,
                       .month = 12,
                       .day = (uint8_t)day,
                       .hour = (uint8_t)hour,
                       .minute = (uint8_t)minute};
    return wall_clock_seconds_of(&civil);
}

static void begin(void)
{
    stub_audio = (StubAudio){.works = true, .jack = HAL_AUDIO_JACK_SINGLE_ENDED};
    player = (Player){.state = PLAYER_IDLE, .volume = 20};
    prefs = prefs_defaults();
    panels = (Panels){.depth = 1};
    sounder_init(&sounder);
    alarm_clock = (Alarm){.setting = {.hour = 7, .volume = 5, .tone = SOUND_FIRST_TONE}};
}

static PanelAnswer press(PanelKind kind, int row, bool clock_set)
{
    PanelHost host = {.panels = &panels,
                      .player = &player,
                      .sounder = &sounder,
                      .sleep = &sleep_timer,
                      .prefs = &prefs,
                      .alarm = &alarm_clock,
                      .now_seconds = at(26, 22, 30),
                      .clock_set = clock_set};
    panels.note[0] = '\0';
    return panel_ok(&host, kind, row);
}

static ListRow row_of(PanelKind kind, int index)
{
    PanelHost host = {.panels = &panels,
                      .sounder = &sounder,
                      .sleep = &sleep_timer,
                      .prefs = &prefs,
                      .alarm = &alarm_clock};
    PanelView view = {.host = &host, .kind = kind};
    ListRow row = {.valid = false};
    CHECK(panel_row(&view, index, &row));
    return row;
}

static void the_next_ring_follows_the_repeat(void)
{
    AlarmSetting setting = {.hour = 7, .minute = 30};
    CHECK_EQUAL(at(26, 7, 30), alarm_next(&setting, at(26, 7, 29)));
    CHECK_EQUAL(at(27, 7, 30), alarm_next(&setting, at(26, 7, 30)));
    setting.repeat = ALARM_WEEKDAYS;
    CHECK_EQUAL(at(28, 7, 30), alarm_next(&setting, at(25, 8, 0)));
    setting.repeat = ALARM_WEEKENDS;
    CHECK_EQUAL(at(27, 7, 30), alarm_next(&setting, at(26, 8, 0)));
    CHECK_EQUAL(at(31, 7, 30) + 2 * DAY, alarm_next(&setting, at(27, 8, 0)));
}

static void it_rings_once_and_turns_itself_off(void)
{
    begin();
    alarm_arm(&alarm_clock, true, at(26, 22, 0));
    CHECK_EQUAL(ALARM_NOTHING, alarm_step(&alarm_clock, true, at(27, 6, 59), 0));
    CHECK_EQUAL(ALARM_NOTHING, alarm_step(&alarm_clock, false, at(27, 7, 0), 0));
    CHECK_EQUAL(ALARM_RING, alarm_step(&alarm_clock, true, at(27, 7, 0), 0));
    CHECK_EQUAL(ALARM_NOTHING, alarm_step(&alarm_clock, true, at(27, 7, 0), 100));
    alarm_stop(&alarm_clock, at(27, 7, 1));
    CHECK(!alarm_clock.setting.on);
    CHECK_EQUAL(ALARM_WAITING, alarm_clock.state);
}

static void a_repeating_alarm_waits_for_the_next_day(void)
{
    begin();
    alarm_clock.setting.repeat = ALARM_EVERY_DAY;
    alarm_arm(&alarm_clock, true, at(26, 22, 0));
    CHECK_EQUAL(ALARM_RING, alarm_step(&alarm_clock, true, at(27, 7, 0), 0));
    alarm_stop(&alarm_clock, at(27, 7, 0));
    CHECK(alarm_clock.setting.on);
    CHECK_EQUAL(at(28, 7, 0), alarm_clock.setting.due);
    CHECK_EQUAL(ALARM_NOTHING, alarm_step(&alarm_clock, true, at(27, 7, 0), 0));
}

static void snoozing_rings_again_and_nobody_answering_gives_up(void)
{
    begin();
    alarm_arm(&alarm_clock, true, at(26, 22, 0));
    CHECK_EQUAL(ALARM_RING, alarm_step(&alarm_clock, true, at(27, 7, 0), 0));
    alarm_snooze(&alarm_clock, 1000);
    uint32_t again = 1000 + ALARM_SNOOZE_MINUTES * 60 * 1000;
    CHECK_EQUAL(ALARM_NOTHING, alarm_step(&alarm_clock, true, at(27, 7, 8), again - 1));
    CHECK_EQUAL(ALARM_RING, alarm_step(&alarm_clock, true, at(27, 7, 9), again));
    CHECK_EQUAL(ALARM_GIVE_UP,
                alarm_step(&alarm_clock, true, at(27, 7, 29), again + ALARM_RING_MS));
}

static void a_little_late_still_rings_and_very_late_waits(void)
{
    begin();
    alarm_arm(&alarm_clock, true, at(26, 22, 0));
    Alarm kept = alarm_clock;
    CHECK_EQUAL(ALARM_RING, alarm_step(&alarm_clock, true, at(27, 7, 4), 0));
    alarm_clock = kept;
    CHECK_EQUAL(ALARM_NOTHING, alarm_step(&alarm_clock, true, at(27, 9, 0), 0));
    CHECK_EQUAL(at(28, 7, 0), alarm_clock.setting.due);
}

static void setting_the_clock_back_moves_the_ring(void)
{
    begin();
    alarm_arm(&alarm_clock, true, at(27, 8, 0));
    CHECK_EQUAL(ALARM_NOTHING, alarm_step(&alarm_clock, true, at(26, 6, 0), 0));
    CHECK_EQUAL(at(26, 7, 0), alarm_clock.setting.due);
}

static void the_setting_survives_saving(void)
{
    begin();
    AlarmSetting back;
    uint8_t bytes[ALARM_FILE_BYTES];
    alarm_clock.setting.minute = 45;
    alarm_clock.setting.source = ALARM_ALBUM;
    alarm_clock.setting.name_hash = 0x12345678;
    strcpy(alarm_clock.setting.name, "Blue Train");
    alarm_arm(&alarm_clock, true, at(26, 22, 0));
    alarm_encode(&alarm_clock.setting, bytes);
    CHECK(alarm_decode(bytes, sizeof bytes, &back));
    CHECK(back.on);
    CHECK_EQUAL(45, back.minute);
    CHECK_EQUAL(alarm_clock.setting.due, back.due);
    CHECK_EQUAL(0x12345678, back.name_hash);
    CHECK(strcmp(back.name, "Blue Train") == 0);
    bytes[7]++;
    CHECK(!alarm_decode(bytes, sizeof bytes, &back));
}

static void the_volume_climbs(void)
{
    begin();
    CHECK_EQUAL(25, alarm_level(&alarm_clock));
    CHECK_EQUAL(32, alarm_portion(&alarm_clock, 0, 256));
    CHECK_EQUAL(144, alarm_portion(&alarm_clock, ALARM_RAMP_MS / 2, 256));
    CHECK_EQUAL(256, alarm_portion(&alarm_clock, ALARM_RAMP_MS, 256));
}

static void changing_the_hour_turns_it_on_and_says_when(void)
{
    begin();
    PanelHost host = {.panels = &panels, .alarm = &alarm_clock};
    CHECK(!panel_change(&host, PANEL_ALARM, 2, 1));
    CHECK_EQUAL(PANEL_STAY, press(PANEL_ALARM, 2, true).act);
    CHECK(strcmp(row_of(PANEL_ALARM, 2).value, "< 07 >") == 0);
    CHECK(panel_change(&host, PANEL_ALARM, 2, -1));
    (void)press(PANEL_ALARM, 2, true);
    CHECK_EQUAL(6, alarm_clock.setting.hour);
    CHECK(alarm_clock.setting.on);
    CHECK(strstr(panels.note, "Rings in 7 h 30 min") == panels.note);
    CHECK(strcmp(row_of(PANEL_UTILITIES, 1).value, "06:00") == 0);
    (void)press(PANEL_ALARM, 1, true);
    CHECK(!alarm_clock.setting.on);
}

static void it_needs_the_clock(void)
{
    begin();
    (void)press(PANEL_ALARM, 1, false);
    CHECK(!alarm_clock.setting.on);
    CHECK(strstr(panels.note, "Set the clock first") == panels.note);
}

static void choosing_a_tone_plays_it(void)
{
    begin();
    (void)press(PANEL_ALARM_SOUND, 5, true);
    CHECK_EQUAL(SOUND_BEEPS, alarm_clock.setting.tone);
    CHECK(strcmp(stub_audio.path, "/.echo/sounds/beeps.flac") == 0);
    CHECK(row_of(PANEL_ALARM_SOUND, 5).marked);
    CHECK_EQUAL(SOUNDER_NONE, sounder.last);
    CHECK(!sounder_skip(&sounder, &player, 1));
    (void)press(PANEL_ALARM_SOUND, 5, true);
    CHECK_EQUAL(SOUNDER_NONE, sounder.sound);
    CHECK(!sounder_toggle(&sounder, &player));
}

int main(void)
{
    static const CheckCase cases[] = {
        the_next_ring_follows_the_repeat,
        it_rings_once_and_turns_itself_off,
        a_repeating_alarm_waits_for_the_next_day,
        snoozing_rings_again_and_nobody_answering_gives_up,
        a_little_late_still_rings_and_very_late_waits,
        setting_the_clock_back_moves_the_ring,
        the_setting_survives_saving,
        the_volume_climbs,
        changing_the_hour_turns_it_on_and_says_when,
        it_needs_the_clock,
        choosing_a_tone_plays_it,
    };
    return check_run(cases, (int)(sizeof cases / sizeof cases[0]));
}
