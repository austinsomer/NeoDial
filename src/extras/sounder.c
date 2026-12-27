#include "neodial/sounder.h"

#include "core/string_builder.h"

enum {
    PATH_BYTES = 48,
    FIRST_TOKEN = 0x40000000
};

typedef struct Sound {
    char name[16];
    char file[16];
} Sound;

static const Sound SOUNDS[SOUND_COUNT] = {
    [SOUND_RAIN] = {"Rain", "rain"},
    [SOUND_THUNDERSTORM] = {"Thunderstorm", "thunderstorm"},
    [SOUND_WAVES] = {"Waves", "waves"},
    [SOUND_CRICKETS] = {"Crickets", "crickets"},
    [SOUND_FIRE] = {"Fire", "fire"},
    [SOUND_BROWN_NOISE] = {"Brown noise", "brown-noise"},
    [SOUND_SUNRISE] = {"Sunrise", "sunrise"},
    [SOUND_CHIMES] = {"Chimes", "chimes"},
    [SOUND_HARP] = {"Harp", "harp"},
    [SOUND_MUSIC_BOX] = {"Music box", "music-box"},
    [SOUND_BEEPS] = {"Beeps", "beeps"},
    [SOUND_BELLS] = {"Bells", "bells"},
    [SOUND_BUZZER] = {"Buzzer", "buzzer"},
    [SOUND_SIREN] = {"Siren", "siren"},
};

void sounder_init(Sounder *sounder)
{
    *sounder = (Sounder){.sound = SOUNDER_NONE, .last = SOUNDER_NONE, .token = FIRST_TOKEN};
}

const char *sounder_name(int sound)
{
    return sound >= 0 && sound < SOUND_COUNT ? SOUNDS[sound].name : "Off";
}

bool sounder_is_tone(int sound)
{
    return sound >= SOUND_FIRST_TONE;
}

static void sound_path(int sound, char *path, uint32_t capacity)
{
    StringBuilder builder = string_builder_make(path, capacity);
    string_builder_append(&builder, "/.echo/sounds/");
    string_builder_append(&builder, SOUNDS[sound].file);
    string_builder_append(&builder, ".flac");
}

static bool start(Sounder *sounder, int sound)
{
    char path[PATH_BYTES];
    sound_path(sound, path, sizeof path);
    hal_audio_set_replay_gain(0, 0, false);
    sounder->sound = hal_audio_play(path, 0, ++sounder->token) ? sound : SOUNDER_NONE;
    if (sounder->sound == SOUNDER_NONE) {
        return false;
    }
    (void)hal_audio_queue_next(path, sounder->token + 1);
    return true;
}

bool sounder_play(Sounder *sounder, Player *player, int sound)
{
    player_release_output(player);
    sounder->jack = hal_audio_jack();
    sounder->paused = false;
    if (!start(sounder, sound)) {
        return false;
    }
    sounder->last = sounder_is_tone(sound) ? sounder->last : sound;
    return true;
}

void sounder_stop(Sounder *sounder)
{
    if (sounder->sound != SOUNDER_NONE) {
        hal_audio_pause();
        sounder->sound = SOUNDER_NONE;
    }
    sounder->paused = false;
}

bool sounder_toggle(Sounder *sounder, Player *player)
{
    if (sounder->sound != SOUNDER_NONE) {
        bool sleeping = !sounder_is_tone(sounder->sound);
        sounder_stop(sounder);
        sounder->paused = sleeping;
        return true;
    }
    return sounder->paused && sounder_play(sounder, player, sounder->last);
}

bool sounder_skip(Sounder *sounder, Player *player, int direction)
{
    int count = SOUND_SLEEP_COUNT;
    if (sounder->sound == SOUNDER_NONE || sounder_is_tone(sounder->sound)) {
        return false;
    }
    (void)sounder_play(sounder, player, (sounder->sound + direction + count) % count);
    return true;
}

static void follow_jack(Sounder *sounder)
{
    HalAudioJack jack = hal_audio_jack();
    bool unplugged = sounder->jack != HAL_AUDIO_JACK_NONE && jack == HAL_AUDIO_JACK_NONE;
    sounder->jack = jack;
    if (unplugged) {
        (void)sounder_toggle(sounder, NULL);
    }
}

void sounder_step(Sounder *sounder, const Player *player)
{
    if (player->loaded) {
        sounder->sound = SOUNDER_NONE;
        sounder->paused = false;
    }
    if (sounder->sound == SOUNDER_NONE) {
        return;
    }
    follow_jack(sounder);
    if (sounder->sound == SOUNDER_NONE) {
        return;
    }
    HalAudioStatus status = hal_audio_status();
    if (status.token == sounder->token + 1) {
        char path[PATH_BYTES];
        sounder->token++;
        sound_path(sounder->sound, path, sizeof path);
        (void)hal_audio_queue_next(path, sounder->token + 1);
    } else if (status.state == HAL_AUDIO_STOPPED) {
        if (status.failed) {
            sounder->sound = SOUNDER_NONE;
        } else {
            (void)start(sounder, sounder->sound);
        }
    }
}

void sounder_level(SounderLevel *state, uint8_t volume, uint32_t portion)
{
    uint8_t level = (uint8_t)((volume * portion + SOUNDER_WHOLE - 1) / SOUNDER_WHOLE);
    bool faded = portion < SOUNDER_WHOLE;
    if (!faded && !state->faded) {
        return;
    }
    if (!state->faded || state->volume != volume || state->level != level || !faded) {
        hal_audio_set_volume(level);
    }
    *state = (SounderLevel){.volume = volume, .level = level, .faded = faded};
}
