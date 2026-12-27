#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/audio.h"

typedef struct StubAudio {
    bool works;
    char path[64];
    uint32_t next_token;
    uint8_t volume;
    int volume_changes;
    HalAudioJack jack;
    HalAudioStatus status;
} StubAudio;

extern StubAudio stub_audio;

typedef void (*StubListen)(int16_t *mono, uint32_t count, uint32_t rate);

void stub_listen(StubListen source);
