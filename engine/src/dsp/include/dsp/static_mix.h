#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dsp/static_noise.h"

typedef struct StaticMix {
    StaticNoise noise;
    uint32_t music;
    uint32_t music_target;
} StaticMix;

typedef struct StaticRing {
    uint32_t *words;
    uint32_t frames;
    int shift;
} StaticRing;

void static_mix_start(StaticMix *mix, uint32_t sample_rate, uint32_t seed);
void static_mix_set(StaticMix *mix, uint32_t noise, uint32_t music);
bool static_mix_silent(const StaticMix *mix);
void static_mix_over(StaticMix *mix, StaticRing ring, uint32_t from, uint32_t count);
void static_mix_alone(StaticMix *mix, StaticRing ring, uint32_t from, uint32_t count);
