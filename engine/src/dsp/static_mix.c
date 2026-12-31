#include "dsp/static_mix.h"

#include "dsp/click.h"

enum {
    CHANNELS = 2
};

void static_mix_start(StaticMix *mix, uint32_t sample_rate, uint32_t seed)
{
    static_noise_start(&mix->noise, sample_rate, seed);
    mix->music = CLICK_LEVEL_ONE;
    mix->music_target = CLICK_LEVEL_ONE;
}

void static_mix_set(StaticMix *mix, uint32_t noise, uint32_t music)
{
    static_noise_set_level(&mix->noise, noise);
    mix->music_target = music > CLICK_LEVEL_ONE ? CLICK_LEVEL_ONE : music;
}

bool static_mix_silent(const StaticMix *mix)
{
    return mix->noise.level == 0 && mix->noise.target == 0 && mix->music == CLICK_LEVEL_ONE &&
           mix->music_target == CLICK_LEVEL_ONE;
}

static void step_music(StaticMix *mix)
{
    int32_t step =
        ((int32_t)mix->music_target - (int32_t)mix->music) / (1 << STATIC_NOISE_RAMP_SHIFT);
    if (step == 0 && mix->music != mix->music_target) {
        step = mix->music_target > mix->music ? 1 : -1;
    }
    mix->music = (uint32_t)((int32_t)mix->music + step);
}

static void write_mix(StaticMix *mix, StaticRing ring, uint32_t from, uint32_t count, bool over)
{
    uint32_t frame = from % ring.frames;
    for (uint32_t index = 0; index < count; index++) {
        int32_t noise = static_noise_next(&mix->noise);
        uint32_t *words = &ring.words[CHANNELS * frame];
        step_music(mix);
        for (int channel = 0; channel < CHANNELS; channel++) {
            int32_t sample = 0;
            if (over) {
                int64_t music = (int32_t)words[channel] >> ring.shift;
                sample = (int32_t)(music * mix->music / CLICK_LEVEL_ONE);
            }
            words[channel] = (uint32_t)click_add(sample, noise) << ring.shift;
        }
        frame = frame + 1 == ring.frames ? 0 : frame + 1;
    }
}

void static_mix_over(StaticMix *mix, StaticRing ring, uint32_t from, uint32_t count)
{
    write_mix(mix, ring, from, count, true);
}

void static_mix_alone(StaticMix *mix, StaticRing ring, uint32_t from, uint32_t count)
{
    write_mix(mix, ring, from, count, false);
}
