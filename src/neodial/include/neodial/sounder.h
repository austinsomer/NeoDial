#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/player.h"

enum {
    SOUNDER_NONE = -1,
    SOUNDER_WHOLE = 256
};

typedef enum SoundId {
    SOUND_RAIN,
    SOUND_THUNDERSTORM,
    SOUND_WAVES,
    SOUND_CRICKETS,
    SOUND_FIRE,
    SOUND_BROWN_NOISE,
    SOUND_SLEEP_COUNT,
    SOUND_FIRST_TONE = SOUND_SLEEP_COUNT,
    SOUND_SUNRISE = SOUND_FIRST_TONE,
    SOUND_CHIMES,
    SOUND_HARP,
    SOUND_MUSIC_BOX,
    SOUND_BEEPS,
    SOUND_BELLS,
    SOUND_BUZZER,
    SOUND_SIREN,
    SOUND_COUNT
} SoundId;

typedef struct Sounder {
    int sound;
    int last;
    bool paused;
    uint32_t token;
    HalAudioJack jack;
} Sounder;

typedef struct SounderLevel {
    uint8_t volume;
    uint8_t level;
    bool faded;
} SounderLevel;

void sounder_init(Sounder *sounder);
const char *sounder_name(int sound);
bool sounder_is_tone(int sound);
bool sounder_play(Sounder *sounder, Player *player, int sound);
void sounder_stop(Sounder *sounder);
bool sounder_toggle(Sounder *sounder, Player *player);
bool sounder_skip(Sounder *sounder, Player *player, int direction);
void sounder_step(Sounder *sounder, const Player *player);
void sounder_level(SounderLevel *state, uint8_t volume, uint32_t portion);
