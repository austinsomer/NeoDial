#include <math.h>
#include <string.h>

#include "check.h"
#include "hal_stubs.h"
#include "neodial/meter.h"

static double tone_hertz;
static double tone_level;

static void play_tone(int16_t *mono, uint32_t count, uint32_t rate)
{
    for (uint32_t index = 0; index < count; index++) {
        mono[index] =
            (int16_t)(32767.0 * tone_level * sin(2.0 * acos(-1.0) * tone_hertz * index / rate));
    }
}

static int loudest(const Meter *meter)
{
    int best = 0;
    for (int index = 1; index < METER_BANDS; index++) {
        best = meter->level[index] > meter->level[best] ? index : best;
    }
    return best;
}

static Meter heard(double hertz, double level)
{
    Meter meter = {.lit = false};
    tone_hertz = hertz;
    tone_level = level;
    stub_listen(play_tone);
    CHECK(meter_step(&meter, true, METER_PERIOD_MS));
    return meter;
}

static double band_hertz(int index)
{
    return 60.0 * pow(250.0, (double)index / (METER_BANDS - 1));
}

static void a_tone_lights_its_own_band_most(void)
{
    for (int index = 0; index < METER_BANDS; index++) {
        Meter meter = heard(band_hertz(index), 0.1);
        int away = loudest(&meter) - index;
        CHECK(away >= -1 && away <= 1);
        CHECK(meter.level[index] > 5 * METER_ROW_ONE);
    }
}

static void every_audible_tone_shows_somewhere(void)
{
    for (double hertz = 50.0; hertz < 16000.0; hertz *= 1.03) {
        Meter meter = heard(hertz, 0.1);
        CHECK(meter.level[loudest(&meter)] > 6 * METER_ROW_ONE);
    }
}

static void a_louder_tone_reaches_higher(void)
{
    Meter quiet = heard(1000.0, 0.02);
    Meter loud = heard(1000.0, 0.2);
    int gained = loud.level[loudest(&loud)] - quiet.level[loudest(&quiet)];
    CHECK(gained > 5 * METER_ROW_ONE && gained < 8 * METER_ROW_ONE);
}

static void full_scale_stays_on_the_screen(void)
{
    for (int index = 0; index < METER_BANDS; index++) {
        Meter meter = heard(band_hertz(index), 1.0);
        CHECK(meter.level[loudest(&meter)] <= METER_ROWS * METER_ROW_ONE);
    }
}

static void silence_leaves_it_dark(void)
{
    Meter meter = heard(1000.0, 0.0);
    CHECK(!meter.lit);
}

static void it_fades_after_the_music_stops(void)
{
    Meter meter = heard(1000.0, 0.5);
    CHECK(meter.lit);
    uint32_t now_ms = METER_PERIOD_MS;
    for (int step = 0; step < 200 && meter.lit; step++) {
        now_ms += METER_PERIOD_MS;
        CHECK(meter_step(&meter, false, now_ms));
    }
    CHECK(!meter.lit);
    CHECK(!meter_step(&meter, false, now_ms + METER_PERIOD_MS));
}

static void it_waits_when_the_player_has_nothing_to_spare(void)
{
    Meter meter = heard(1000.0, 0.5);
    Meter before = meter;
    stub_listen(NULL);
    CHECK(!meter_step(&meter, true, 2 * METER_PERIOD_MS));
    CHECK(memcmp(before.level, meter.level, sizeof meter.level) == 0);
}

static void it_steps_no_faster_than_its_period(void)
{
    Meter meter = heard(1000.0, 0.5);
    CHECK(!meter_step(&meter, true, METER_PERIOD_MS + 1));
}

static void drawing_in_strips_matches_drawing_at_once(void)
{
    static Color whole[240 * 320];
    static Color strips[240 * 320];
    Meter meter = heard(400.0, 0.3);
    const Palette *palette = palette_of(PALETTE_HIFI);
    Canvas canvas = canvas_make(whole, (Rect){0, 0, 240, 320});
    meter_draw(&canvas, &meter, palette, (MeterPlace){40, METER_ROWS});
    for (int top = 0; top < 320; top += 32) {
        Canvas strip = canvas_make(strips + top * 240, (Rect){0, top, 240, 32});
        meter_draw(&strip, &meter, palette, (MeterPlace){40, METER_ROWS});
    }
    CHECK(memcmp(whole, strips, sizeof whole) == 0);
}

int main(void)
{
    CHECK_RUN(a_tone_lights_its_own_band_most, every_audible_tone_shows_somewhere,
              a_louder_tone_reaches_higher, full_scale_stays_on_the_screen, silence_leaves_it_dark,
              it_fades_after_the_music_stops, it_waits_when_the_player_has_nothing_to_spare,
              it_steps_no_faster_than_its_period, drawing_in_strips_matches_drawing_at_once);
}
