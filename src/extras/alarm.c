#include "neodial/alarm.h"

#include "core/hash.h"
#include "core/wall_clock.h"
#include "hal/audio.h"
#include "hal/storage.h"
#include "neodial/catalog.h"
#include "neodial/sounder.h"

enum {
    MAGIC_BYTES = 4,
    VERSION = 1,
    NAME_AT = 24,
    HASH_AT = ALARM_FILE_BYTES - 4,
    DAY_SECONDS = 24 * 60 * 60,
    HOUR_SECONDS = 60 * 60,
    WEEK = 7,
    SUNDAY = 0,
    SATURDAY = 6,
    FIRST_PORTION = 8,
    DETAIL_BYTES = 64
};

const char ALARM_PATH[] = "/.echo/alarm.bin";

static const char MAGIC[MAGIC_BYTES] = {'N', 'D', 'A', 'L'};
static const char REPEAT_NAMES[ALARM_REPEAT_COUNT][12] = {"Once", "Every day", "Weekdays",
                                                          "Weekends"};

static void put_le32(uint8_t *bytes, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[index] = (uint8_t)(value >> (8 * index));
    }
}

static uint32_t le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

void alarm_encode(const AlarmSetting *setting, uint8_t *bytes)
{
    for (int index = 0; index < ALARM_FILE_BYTES; index++) {
        bytes[index] = index < MAGIC_BYTES ? (uint8_t)MAGIC[index] : 0;
    }
    bytes[4] = VERSION;
    bytes[5] = setting->on;
    bytes[6] = setting->hour;
    bytes[7] = setting->minute;
    bytes[8] = setting->repeat;
    bytes[9] = setting->volume;
    bytes[10] = setting->source;
    bytes[11] = setting->tone;
    put_le32(bytes + 12, setting->name_hash);
    put_le32(bytes + 16, setting->due);
    for (int index = 0; index < ALARM_NAME_BYTES; index++) {
        bytes[NAME_AT + index] = (uint8_t)setting->name[index];
    }
    put_le32(bytes + HASH_AT, hash_update(HASH_START, bytes, HASH_AT));
}

bool alarm_decode(const uint8_t *bytes, uint32_t length, AlarmSetting *setting)
{
    if (length < ALARM_FILE_BYTES ||
        le32(bytes + HASH_AT) != hash_update(HASH_START, bytes, HASH_AT)) {
        return false;
    }
    for (int index = 0; index < MAGIC_BYTES; index++) {
        if (bytes[index] != (uint8_t)MAGIC[index]) {
            return false;
        }
    }
    if (bytes[4] != VERSION || bytes[6] >= 24 || bytes[7] >= 60 || bytes[8] >= ALARM_REPEAT_COUNT ||
        bytes[9] == 0 || bytes[9] > ALARM_VOLUME_STEPS || bytes[10] >= ALARM_SOURCE_COUNT ||
        bytes[11] < SOUND_FIRST_TONE || bytes[11] >= SOUND_COUNT) {
        return false;
    }
    *setting = (AlarmSetting){.on = bytes[5] != 0,
                              .hour = bytes[6],
                              .minute = bytes[7],
                              .repeat = bytes[8],
                              .volume = bytes[9],
                              .source = bytes[10],
                              .tone = bytes[11],
                              .name_hash = le32(bytes + 12),
                              .due = le32(bytes + 16)};
    for (int index = 0; index < ALARM_NAME_BYTES - 1; index++) {
        setting->name[index] = (char)bytes[NAME_AT + index];
    }
    return true;
}

void alarm_load(Alarm *alarm)
{
    uint8_t bytes[ALARM_FILE_BYTES];
    HalFile file;
    *alarm = (Alarm){.setting = {.hour = 7, .volume = 5, .tone = SOUND_FIRST_TONE}, .loaded = true};
    if (hal_file_open(&file, ALARM_PATH)) {
        if (hal_file_read(file, 0, bytes, sizeof bytes)) {
            (void)alarm_decode(bytes, sizeof bytes, &alarm->setting);
        }
        hal_file_close(&file);
    }
}

bool alarm_save(const Alarm *alarm)
{
    uint8_t bytes[ALARM_FILE_BYTES];
    alarm_encode(&alarm->setting, bytes);
    return hal_file_write_at(ALARM_PATH, 0, bytes, sizeof bytes);
}

static bool rings_on(uint8_t repeat, uint32_t weekday)
{
    bool weekend = weekday == SUNDAY || weekday == SATURDAY;
    return repeat == ALARM_WEEKDAYS ? !weekend : repeat != ALARM_WEEKENDS || weekend;
}

uint32_t alarm_next(const AlarmSetting *setting, uint32_t now_seconds)
{
    uint32_t due = now_seconds - now_seconds % DAY_SECONDS +
                   (uint32_t)setting->hour * HOUR_SECONDS + (uint32_t)setting->minute * 60;
    for (int day = 0; day <= WEEK; day++) {
        if (due > now_seconds && rings_on(setting->repeat, wall_clock_weekday(due))) {
            break;
        }
        due += DAY_SECONDS;
    }
    return due;
}

void alarm_arm(Alarm *alarm, bool on, uint32_t now_seconds)
{
    alarm->state = ALARM_WAITING;
    alarm->setting.on = on;
    alarm->setting.due = alarm_next(&alarm->setting, now_seconds);
}

static AlarmEvent ring(Alarm *alarm, uint32_t now_ms)
{
    alarm->state = ALARM_RINGING;
    alarm->since_ms = now_ms;
    return ALARM_RING;
}

AlarmEvent alarm_step(Alarm *alarm, bool clock_set, uint32_t now_seconds, uint32_t now_ms)
{
    if (alarm->state == ALARM_RINGING) {
        return now_ms - alarm->since_ms >= ALARM_RING_MS ? ALARM_GIVE_UP : ALARM_NOTHING;
    }
    if (alarm->state == ALARM_SNOOZED) {
        return now_ms - alarm->since_ms >= ALARM_SNOOZE_MINUTES * 60 * 1000 ? ring(alarm, now_ms)
                                                                            : ALARM_NOTHING;
    }
    if (!alarm->setting.on || !clock_set) {
        return ALARM_NOTHING;
    }
    uint32_t due = alarm->setting.due;
    bool late = now_seconds > due + ALARM_LATE_SECONDS;
    bool moved = now_seconds < due && due != alarm_next(&alarm->setting, now_seconds);
    if (late || moved) {
        alarm_arm(alarm, true, now_seconds);
        (void)alarm_save(alarm);
        return ALARM_NOTHING;
    }
    return now_seconds >= due ? ring(alarm, now_ms) : ALARM_NOTHING;
}

void alarm_snooze(Alarm *alarm, uint32_t now_ms)
{
    alarm->state = ALARM_SNOOZED;
    alarm->since_ms = now_ms;
}

void alarm_stop(Alarm *alarm, uint32_t now_seconds)
{
    alarm_arm(alarm, alarm->setting.on && alarm->setting.repeat != ALARM_ONCE, now_seconds);
    (void)alarm_save(alarm);
}

uint8_t alarm_level(const Alarm *alarm)
{
    return (uint8_t)(alarm->setting.volume * HAL_AUDIO_VOLUME_MAX / ALARM_VOLUME_STEPS);
}

uint32_t alarm_portion(const Alarm *alarm, uint32_t now_ms, uint32_t whole)
{
    uint32_t since = now_ms - alarm->since_ms;
    if (since >= ALARM_RAMP_MS) {
        return whole;
    }
    uint32_t first = whole / FIRST_PORTION;
    return first + since * (whole - first) / ALARM_RAMP_MS;
}

BrowseQuery alarm_list(AlarmSource source)
{
    return browse_root_query(source == ALARM_PLAYLIST ? BROWSE_PLAYLISTS
                             : source == ALARM_ARTIST ? BROWSE_ARTISTS
                                                      : BROWSE_ALBUMS);
}

bool alarm_item(const Library *library, AlarmSource source, uint32_t position,
                AlarmSetting *setting)
{
    BrowseItem item;
    BrowseQuery list = alarm_list(source);
    char detail[DETAIL_BYTES] = "";
    BrowseText text = {setting->name, sizeof setting->name, detail, sizeof detail};
    if (!browse_item(library, list, position, &item) ||
        !browse_item_text(library, list, item, text)) {
        return false;
    }
    CatalogAlbum album;
    if (source == ALARM_ALBUM && catalog_album(library, item.index, &album)) {
        StringBuilder artist = string_builder_make(detail, sizeof detail);
        string_builder_append(&artist, album.artist);
    }
    uint32_t hash = HASH_START;
    for (const char *at = setting->name; *at != '\0'; at++) {
        hash = hash_update(hash, at, 1);
    }
    for (const char *at = detail; source == ALARM_ALBUM && *at != '\0'; at++) {
        hash = hash_update(hash, at, 1);
    }
    setting->source = (uint8_t)source;
    setting->name_hash = hash;
    return true;
}

bool alarm_music(const Alarm *alarm, const Library *library, BrowseQuery *query)
{
    AlarmSource source = (AlarmSource)alarm->setting.source;
    if (source == ALARM_TONE) {
        return false;
    }
    BrowseQuery list = alarm_list(source);
    uint32_t count = browse_count(library, list);
    AlarmSetting found = {.on = false};
    for (uint32_t position = 0; position < count; position++) {
        BrowseItem item;
        if (alarm_item(library, source, position, &found) &&
            found.name_hash == alarm->setting.name_hash &&
            browse_item(library, list, position, &item) && browse_child(list, item, query)) {
            *query = source == ALARM_ARTIST ? browse_group_tracks(*query) : *query;
            return browse_count(library, *query) > 0;
        }
    }
    return false;
}

const char *alarm_repeat_name(int repeat)
{
    return REPEAT_NAMES[repeat];
}

void alarm_wait_text(uint32_t seconds, StringBuilder *builder)
{
    uint32_t minutes = (seconds + 59) / 60;
    uint32_t hours = minutes / 60;
    if (hours >= 24) {
        string_builder_append_unsigned(builder, hours / 24);
        string_builder_append(builder, hours / 24 == 1 ? " day" : " days");
        return;
    }
    if (hours > 0) {
        string_builder_append_unsigned(builder, hours);
        string_builder_append(builder, " h ");
    }
    string_builder_append_unsigned(builder, minutes % 60);
    string_builder_append(builder, " min");
}
