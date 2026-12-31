#include "check.h"
#include "dsp/click.h"
#include "dsp/static_mix.h"

enum {
    RATE = 44100,
    FRAMES = 1000,
    SHIFT = 8,
    TONE = 4000000,
    SETTLE = RATE
};

static uint32_t words[2 * FRAMES];
static StaticMix mix;

static StaticRing ring(void)
{
    return (StaticRing){words, FRAMES, SHIFT};
}

static int32_t sample_at(uint32_t frame)
{
    return (int32_t)words[2 * frame] >> SHIFT;
}

static void fill_tone(void)
{
    for (uint32_t index = 0; index < 2 * FRAMES; index++) {
        words[index] = (uint32_t)TONE << SHIFT;
    }
}

static void without_static_the_music_is_untouched(void)
{
    static_mix_start(&mix, RATE, 3);
    fill_tone();
    static_mix_over(&mix, ring(), 0, FRAMES);
    CHECK(static_mix_silent(&mix));
    for (uint32_t frame = 0; frame < FRAMES; frame++) {
        CHECK_EQUAL(TONE, sample_at(frame));
    }
}

static void the_music_fades_without_a_jump(void)
{
    static_mix_start(&mix, RATE, 3);
    static_mix_set(&mix, 0, 0);
    int32_t before = TONE;
    for (int round = 0; round < SETTLE / FRAMES; round++) {
        fill_tone();
        static_mix_over(&mix, ring(), 0, FRAMES);
        for (uint32_t frame = 0; frame < FRAMES; frame++) {
            CHECK(sample_at(frame) <= before && before - sample_at(frame) < TONE / 1000);
            before = sample_at(frame);
        }
    }
    CHECK_EQUAL(0, before);
    CHECK(!static_mix_silent(&mix));
}

static void a_range_wraps_round_the_ring(void)
{
    static_mix_start(&mix, RATE, 3);
    fill_tone();
    static_mix_alone(&mix, ring(), FRAMES * 5 - 10, 20);
    CHECK_EQUAL(0, sample_at(FRAMES - 10));
    CHECK_EQUAL(0, sample_at(9));
    CHECK_EQUAL(TONE, sample_at(10));
    CHECK_EQUAL(TONE, sample_at(FRAMES - 11));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(without_static_the_music_is_untouched),
        TEST_CASE(the_music_fades_without_a_jump),
        TEST_CASE(a_range_wraps_round_the_ring),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
