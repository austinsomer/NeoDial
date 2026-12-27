#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/string_builder.h"
#include "library/library_browse.h"

extern const char ALARM_PATH[];

enum {
    ALARM_NAME_BYTES = 64,
    ALARM_FILE_BYTES = 96,
    ALARM_VOLUME_STEPS = 10,
    ALARM_LATE_SECONDS = 5 * 60,
    ALARM_SNOOZE_MINUTES = 9,
    ALARM_RAMP_MS = 30000,
    ALARM_RING_MS = 20 * 60 * 1000
};

typedef enum AlarmRepeat {
    ALARM_ONCE,
    ALARM_EVERY_DAY,
    ALARM_WEEKDAYS,
    ALARM_WEEKENDS,
    ALARM_REPEAT_COUNT
} AlarmRepeat;

typedef enum AlarmSource {
    ALARM_TONE,
    ALARM_PLAYLIST,
    ALARM_ARTIST,
    ALARM_ALBUM,
    ALARM_SOURCE_COUNT
} AlarmSource;

typedef enum AlarmState {
    ALARM_WAITING,
    ALARM_RINGING,
    ALARM_SNOOZED
} AlarmState;

typedef enum AlarmEvent {
    ALARM_NOTHING,
    ALARM_RING,
    ALARM_GIVE_UP
} AlarmEvent;

typedef struct AlarmSetting {
    bool on;
    uint8_t hour;
    uint8_t minute;
    uint8_t repeat;
    uint8_t volume;
    uint8_t source;
    uint8_t tone;
    uint32_t name_hash;
    uint32_t due;
    char name[ALARM_NAME_BYTES];
} AlarmSetting;

typedef struct Alarm {
    AlarmSetting setting;
    AlarmState state;
    uint32_t since_ms;
    bool loaded;
} Alarm;

void alarm_encode(const AlarmSetting *setting, uint8_t *bytes);
bool alarm_decode(const uint8_t *bytes, uint32_t length, AlarmSetting *setting);
void alarm_load(Alarm *alarm);
bool alarm_save(const Alarm *alarm);

uint32_t alarm_next(const AlarmSetting *setting, uint32_t now_seconds);
void alarm_arm(Alarm *alarm, bool on, uint32_t now_seconds);
AlarmEvent alarm_step(Alarm *alarm, bool clock_set, uint32_t now_seconds, uint32_t now_ms);
void alarm_snooze(Alarm *alarm, uint32_t now_ms);
void alarm_stop(Alarm *alarm, uint32_t now_seconds);
uint8_t alarm_level(const Alarm *alarm);
uint32_t alarm_portion(const Alarm *alarm, uint32_t now_ms, uint32_t whole);

BrowseQuery alarm_list(AlarmSource source);
bool alarm_item(const Library *library, AlarmSource source, uint32_t position,
                AlarmSetting *setting);
bool alarm_music(const Alarm *alarm, const Library *library, BrowseQuery *query);

const char *alarm_repeat_name(int repeat);
void alarm_wait_text(uint32_t seconds, StringBuilder *builder);
