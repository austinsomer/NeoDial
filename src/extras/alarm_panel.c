#include "neodial/alarm_panel.h"

#include "neodial/clock_setup.h"

enum {
    ON_ROW = 1,
    HOUR_ROW,
    MINUTE_ROW,
    REPEAT_ROW,
    SOUND_ROW,
    VOLUME_ROW,
    ALARM_ROWS,
    FIRST_TONE_ROW = 1,
    TONES = SOUND_COUNT - SOUND_FIRST_TONE,
    FIRST_MUSIC_ROW = FIRST_TONE_ROW + TONES,
    SOUND_ROWS = FIRST_MUSIC_ROW + ALARM_SOURCE_COUNT - ALARM_PLAYLIST,
    FIRST_LIST_ROW = 1,
    HOURS = 24,
    MINUTES = 60,
    NOON = 12
};

static const char SOURCE_NAMES[ALARM_SOURCE_COUNT][12] = {"", "Playlist", "Artist", "Album"};
static const char LIST_LABELS[ALARM_SOURCE_COUNT][12] = {"", "PLAYLISTS", "ARTISTS", "ALBUMS"};
static const char EMPTY[ALARM_SOURCE_COUNT][24] = {"", "No playlists yet", "No artists yet",
                                                   "No albums yet"};

static PanelAnswer answer(PanelAct act)
{
    return (PanelAnswer){.act = act};
}

static void copy_text(char *buffer, uint32_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

static const Library *library_of(const PanelHost *host)
{
    return &host->store->library;
}

static AlarmSource music_at(int index)
{
    return (AlarmSource)(ALARM_PLAYLIST + index - FIRST_MUSIC_ROW);
}

int alarm_panel_rows(const PanelHost *host, PanelKind kind)
{
    if (kind == PANEL_ALARM_LIST) {
        return FIRST_LIST_ROW +
               (int)browse_count(library_of(host), alarm_list(host->panels->alarm_source));
    }
    return kind == PANEL_ALARM ? ALARM_ROWS : SOUND_ROWS;
}

int alarm_panel_first(const PanelHost *host, PanelKind kind)
{
    const AlarmSetting *setting = &host->alarm->setting;
    if (kind != PANEL_ALARM_SOUND) {
        return 1;
    }
    return setting->source == ALARM_TONE ? FIRST_TONE_ROW + setting->tone - SOUND_FIRST_TONE
                                         : FIRST_MUSIC_ROW + setting->source - ALARM_PLAYLIST;
}

static const char *sound_name(const AlarmSetting *setting)
{
    return setting->source == ALARM_TONE ? sounder_name(setting->tone) : setting->name;
}

static void hour_text(StringBuilder *builder, int hour, bool twelve_hour)
{
    if (twelve_hour) {
        string_builder_append_unsigned(builder, (uint32_t)((hour + NOON - 1) % NOON + 1));
        string_builder_append(builder, hour < NOON ? " AM" : " PM");
        return;
    }
    string_builder_append_char(builder, (char)('0' + hour / 10));
    string_builder_append_char(builder, (char)('0' + hour % 10));
}

static void alarm_row(const PanelHost *host, int index, ListRow *row)
{
    static const char NAMES[ALARM_ROWS][8] = {"",       "Alarm", "Hour",  "Minute",
                                              "Repeat", "Sound", "Volume"};
    const AlarmSetting *setting = &host->alarm->setting;
    StringBuilder value = string_builder_make(row->value, sizeof row->value);
    bool editing = host->panels->editing && index == host->panels->field;
    copy_text(row->title, sizeof row->title, NAMES[index]);
    string_builder_append(&value, editing ? "< " : "");
    switch (index) {
    case ON_ROW:
        string_builder_append(&value, host->alarm->state == ALARM_SNOOZED ? "Snoozing"
                                      : setting->on                       ? "On"
                                                                          : "Off");
        break;
    case HOUR_ROW:
        hour_text(&value, setting->hour, host->prefs->twelve_hour);
        break;
    case MINUTE_ROW:
        hour_text(&value, setting->minute, false);
        break;
    case REPEAT_ROW:
        string_builder_append(&value, alarm_repeat_name(setting->repeat));
        break;
    case SOUND_ROW:
        string_builder_append(&value, sound_name(setting));
        break;
    default:
        string_builder_append_unsigned(&value, setting->volume * 100u / ALARM_VOLUME_STEPS);
        string_builder_append_char(&value, '%');
        break;
    }
    string_builder_append(&value, editing ? " >" : "");
}

static void sound_row(const PanelHost *host, int index, ListRow *row)
{
    const AlarmSetting *setting = &host->alarm->setting;
    if (index < FIRST_MUSIC_ROW) {
        int tone = SOUND_FIRST_TONE + index - FIRST_TONE_ROW;
        copy_text(row->title, sizeof row->title, sounder_name(tone));
        row->marked = setting->source == ALARM_TONE && setting->tone == tone;
        copy_text(row->value, sizeof row->value, host->sounder->sound == tone ? "Playing" : "");
        return;
    }
    AlarmSource source = music_at(index);
    copy_text(row->title, sizeof row->title, SOURCE_NAMES[source]);
    row->marked = setting->source == source;
    copy_text(row->value, sizeof row->value, row->marked ? setting->name : "");
}

static bool list_row(const PanelHost *host, int index, ListRow *row)
{
    AlarmSetting item = {.on = false};
    AlarmSource source = host->panels->alarm_source;
    if (!alarm_item(library_of(host), source, (uint32_t)(index - FIRST_LIST_ROW), &item)) {
        return false;
    }
    copy_text(row->title, sizeof row->title, item.name);
    row->marked =
        host->alarm->setting.source == source && host->alarm->setting.name_hash == item.name_hash;
    return true;
}

bool alarm_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row)
{
    if (kind == PANEL_ALARM_LIST) {
        return list_row(host, index, row);
    }
    if (kind == PANEL_ALARM) {
        alarm_row(host, index, row);
    } else {
        sound_row(host, index, row);
    }
    return true;
}

void alarm_panel_label(const PanelHost *host, PanelKind kind, char *label, uint32_t capacity)
{
    copy_text(label, capacity,
              kind == PANEL_ALARM         ? "ALARM"
              : kind == PANEL_ALARM_SOUND ? "ALARM SOUND"
                                          : LIST_LABELS[host->panels->alarm_source]);
}

static uint8_t wrapped(int value, int steps, int count)
{
    return (uint8_t)(((value + steps) % count + count) % count);
}

bool alarm_panel_change(const PanelHost *host, int index, int steps)
{
    AlarmSetting *setting = &host->alarm->setting;
    if (!host->panels->editing) {
        return false;
    }
    if (index == HOUR_ROW) {
        setting->hour = wrapped(setting->hour, steps > 0 ? 1 : -1, HOURS);
    } else if (index == MINUTE_ROW) {
        setting->minute = wrapped(setting->minute, steps, MINUTES);
    } else {
        int volume = setting->volume + (steps > 0 ? 1 : -1);
        setting->volume = (uint8_t)(volume < 1                    ? 1
                                    : volume > ALARM_VOLUME_STEPS ? ALARM_VOLUME_STEPS
                                                                  : volume);
    }
    return true;
}

static void arm(const PanelHost *host, bool on)
{
    Alarm *alarm = host->alarm;
    StringBuilder note = string_builder_make(host->panels->note, sizeof host->panels->note);
    if (on && !host->clock_set) {
        string_builder_append(&note, "Set the clock first");
        on = false;
    }
    alarm_arm(alarm, on, host->now_seconds);
    if (on) {
        string_builder_append(&note, "Rings in ");
        alarm_wait_text(alarm->setting.due - host->now_seconds, &note);
    }
    if (!alarm_save(alarm)) {
        string_builder_append(&note, note.length > 0 ? ". Not saved" : "Couldn't save it");
    }
}

static PanelAnswer edit(const PanelHost *host, int index)
{
    Panels *panels = host->panels;
    panels->field = index;
    panels->editing = !panels->editing;
    if (!panels->editing) {
        arm(host, index != VOLUME_ROW || host->alarm->setting.on);
        if (index == VOLUME_ROW) {
            panels->note[0] = '\0';
        }
    }
    return answer(PANEL_STAY);
}

static PanelAnswer alarm_ok(const PanelHost *host, int index)
{
    Alarm *alarm = host->alarm;
    switch (index) {
    case ON_ROW:
        arm(host, alarm->state == ALARM_WAITING && !alarm->setting.on);
        return answer(PANEL_STAY);
    case REPEAT_ROW:
        alarm->setting.repeat = (uint8_t)((alarm->setting.repeat + 1) % ALARM_REPEAT_COUNT);
        arm(host, alarm->setting.on);
        return answer(PANEL_STAY);
    case SOUND_ROW:
        return (PanelAnswer){.act = PANEL_OPEN, .kind = PANEL_ALARM_SOUND};
    default:
        return edit(host, index);
    }
}

static PanelAnswer sound_ok(const PanelHost *host, int index)
{
    AlarmSetting *setting = &host->alarm->setting;
    if (index >= FIRST_MUSIC_ROW) {
        AlarmSource source = music_at(index);
        host->panels->alarm_source = source;
        if (alarm_panel_rows(host, PANEL_ALARM_LIST) == FIRST_LIST_ROW) {
            copy_text(host->panels->note, sizeof host->panels->note, EMPTY[source]);
            return answer(PANEL_STAY);
        }
        return (PanelAnswer){.act = PANEL_OPEN, .kind = PANEL_ALARM_LIST};
    }
    int tone = SOUND_FIRST_TONE + index - FIRST_TONE_ROW;
    if (host->sounder->sound == tone) {
        sounder_stop(host->sounder);
        return answer(PANEL_STAY);
    }
    setting->source = ALARM_TONE;
    setting->tone = (uint8_t)tone;
    bool saved = alarm_save(host->alarm);
    if (!sounder_play(host->sounder, host->player, tone)) {
        copy_text(host->panels->note, sizeof host->panels->note, "That sound isn't on the card");
    } else if (!saved) {
        copy_text(host->panels->note, sizeof host->panels->note, "Couldn't save it");
    }
    return answer(PANEL_STAY);
}

PanelAnswer alarm_panel_ok(const PanelHost *host, PanelKind kind, int index)
{
    if (kind == PANEL_ALARM) {
        return alarm_ok(host, index);
    }
    if (kind == PANEL_ALARM_SOUND) {
        return sound_ok(host, index);
    }
    if (!alarm_item(library_of(host), host->panels->alarm_source,
                    (uint32_t)(index - FIRST_LIST_ROW), &host->alarm->setting) ||
        !alarm_save(host->alarm)) {
        copy_text(host->panels->note, sizeof host->panels->note, "Couldn't save it");
    }
    return answer(PANEL_LEAVE);
}

void alarm_panel_summary(const Alarm *alarm, bool twelve_hour, char *text, uint32_t capacity)
{
    if (alarm->state != ALARM_WAITING) {
        copy_text(text, capacity, alarm->state == ALARM_RINGING ? "Ringing" : "Snoozing");
        return;
    }
    if (!alarm->setting.on) {
        copy_text(text, capacity, "Off");
        return;
    }
    StringBuilder builder = string_builder_make(text, capacity);
    clock_setup_time_text(&builder, alarm->setting.hour, alarm->setting.minute, twelve_hour);
}

void alarm_panel_detail(const Alarm *alarm, uint32_t now_ms, char *text, uint32_t capacity)
{
    StringBuilder builder = string_builder_make(text, capacity);
    if (alarm->state == ALARM_RINGING) {
        string_builder_append(&builder, "OK to snooze");
        return;
    }
    string_builder_append(&builder, "Snoozing, ");
    uint32_t since = (now_ms - alarm->since_ms) / 1000;
    uint32_t whole = ALARM_SNOOZE_MINUTES * 60;
    alarm_wait_text(since < whole ? whole - since : 0, &builder);
    string_builder_append(&builder, " left");
}
